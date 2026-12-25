CXX = clang++
PYTHON ?= $(shell command -v python3.15 || command -v python3)
BUILD = .build
OUTPUT ?= dist
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -I$(BUILD)
SOURCES = $(wildcard engine/*.cpp)

.PHONY: frame-data check-frame-data publish-frame-data combat-lab debug test test-online move-data
frame-data: $(BUILD)/frame_data
	@set -e; out=$$(mktemp frame-data/data.js.XXXXXX); trap 'rm -f "$$out"' EXIT; \
		$(BUILD)/frame_data > "$$out"; chmod 644 "$$out"; mv "$$out" frame-data/data.js

check-frame-data: $(BUILD)/frame_data
	"$(PYTHON)" tools/frame_guide.py "$<"

publish-frame-data: $(BUILD)/frame_data
	"$(PYTHON)" tools/frame_guide.py "$<" --publish

$(BUILD)/frame_data: tools/frame_data.cpp tools/frame_exchanges.inl unreal/Source/FightClub/Private/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) $< unreal/Source/FightClub/Private/FightSimulation.cpp -o $@

SESSION = unreal/Source/FightClub/Private
debug: $(OUTPUT)/combate-debug
test: debug
	$(OUTPUT)/combate-debug test

move-data: debug
	$(OUTPUT)/combate-debug save-moves

$(OUTPUT)/combate-debug: tools/combate_debug.cpp unreal/playtest/ReadExchange.h $(SESSION)/ExchangeFormat.cpp $(SESSION)/ExchangeFormat.h $(SESSION)/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	mkdir -p $(OUTPUT)
	$(CXX) $(CPPFLAGS) -I$(SESSION) -Iunreal/playtest $< $(SESSION)/ExchangeFormat.cpp $(SESSION)/FightSimulation.cpp -lz -o $@

ONLINE_SOURCES = tools/net_matches.cpp $(SESSION)/Netplay.cpp $(SESSION)/ExchangeFormat.cpp $(SESSION)/FightSimulation.cpp
$(BUILD)/net_matches: $(ONLINE_SOURCES) $(SESSION)/Netplay.h $(SESSION)/ExchangeFormat.h $(SESSION)/CombatDrill.h $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -I$(SESSION) $(ONLINE_SOURCES) -o $@

test-online: $(BUILD)/net_matches
	$< assets

LAB_SOURCES = tools/combat_lab.cpp $(SESSION)/CombatSession.cpp $(SESSION)/ExchangeFormat.cpp $(SESSION)/FightSimulation.cpp
$(BUILD)/combat_lab: $(LAB_SOURCES) $(SESSION)/ExchangeFormat.h $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -I$(SESSION) $(LAB_SOURCES) -o $@

$(BUILD)/movement: tools/movement.cpp $(SESSION)/MovementSample.h $(SESSION)/CombatSession.cpp $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SESSION)/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -O1 -I$(SESSION) $< $(SESSION)/CombatSession.cpp $(SESSION)/FightSimulation.cpp -o $@

combat-lab: $(BUILD)/combat_lab
	"$(PYTHON)" combat/lab.py --build "$(BUILD)"
	$(MAKE) check-frame-data

$(BUILD):
	mkdir -p $@

$(BUILD)/support_mesh.h: tools/support.py assets/grappler.surface assets/striker.surface | $(BUILD)
	"$(PYTHON)" $^ $@
