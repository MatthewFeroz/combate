CXX = clang++
PYTHON ?= $(shell command -v python3.15 || command -v python3)
BUILD = .build
OUTPUT ?= dist
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -I$(BUILD)
SOURCES = $(wildcard engine/*.cpp)

SESSION = unreal/Source/FightClub/Private
JOBS ?= $(shell getconf _NPROCESSORS_ONLN)
MAKEFLAGS += -j$(JOBS)
SIMULATION := $(shell sed -n 's/^\#include "\(.*\)\.cpp"/\1/p' $(SESSION)/FightSimulation.cpp)
COMPILE = $(CXX) $(CPPFLAGS) -I$(SESSION) -Iunreal/playtest -Wno-shadow -MMD -MP -c $< -o $@

.PHONY: frame-data check-frame-data publish-frame-data combat-lab debug test test-online move-data
frame-data: $(BUILD)/frame_data
	@set -e; out=$$(mktemp frame-data/data.js.XXXXXX); trap 'rm -f "$$out"' EXIT; \
		$(BUILD)/frame_data > "$$out"; chmod 644 "$$out"; mv "$$out" frame-data/data.js

check-frame-data: $(BUILD)/frame_data
	"$(PYTHON)" tools/frame_guide.py "$<"

publish-frame-data: $(BUILD)/frame_data
	"$(PYTHON)" tools/frame_guide.py "$<" --publish

debug: $(OUTPUT)/combate-debug
test: debug
	$(OUTPUT)/combate-debug test

move-data: debug
	$(OUTPUT)/combate-debug save-moves

$(BUILD)/obj/%.o: engine/%.cpp Makefile | $(BUILD)/support_mesh.h $(BUILD)/obj
	$(COMPILE)

$(BUILD)/obj/%.o: tools/%.cpp Makefile | $(BUILD)/support_mesh.h $(BUILD)/obj
	$(COMPILE)

$(BUILD)/obj/%.o: $(SESSION)/%.cpp Makefile | $(BUILD)/support_mesh.h $(BUILD)/obj
	$(COMPILE)

-include $(wildcard $(BUILD)/obj/*.d)

$(BUILD)/libcombate.a: $(SIMULATION:%=$(BUILD)/obj/%.o) $(BUILD)/obj/ExchangeFormat.o $(BUILD)/obj/CombatSession.o
	rm -f $@
	$(AR) -rcs $@ $^

$(BUILD)/%: $(BUILD)/obj/%.o $(BUILD)/libcombate.a
	$(CXX) $^ -lz -o $@

$(BUILD)/net_matches: $(BUILD)/obj/Netplay.o

test-online: $(BUILD)/net_matches
	$< assets

$(OUTPUT)/combate-debug: $(BUILD)/obj/combate_debug.o $(BUILD)/libcombate.a
	mkdir -p $(OUTPUT)
	$(CXX) $^ -lz -o $@

.PRECIOUS: $(BUILD)/obj/%.o

$(BUILD)/movement: tools/movement.cpp $(SESSION)/MovementSample.h $(SESSION)/CombatSession.cpp $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SESSION)/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -O1 -I$(SESSION) $< $(SESSION)/CombatSession.cpp $(SESSION)/FightSimulation.cpp -o $@

combat-lab: $(BUILD)/combat_lab
	"$(PYTHON)" combat/lab.py --build "$(BUILD)"
	$(MAKE) check-frame-data

$(BUILD) $(BUILD)/obj:
	mkdir -p $@

$(BUILD)/support_mesh.h: tools/support.py assets/grappler.surface assets/striker.surface | $(BUILD)
	"$(PYTHON)" $^ $@
