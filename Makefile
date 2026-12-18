CXX = clang++
BUILD = .build
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -I$(BUILD)
SOURCES = $(wildcard engine/*.cpp)

.PHONY: all frame-data check-frame-data publish-frame-data combat-lab
all: $(BUILD)/frame_data $(BUILD)/combat_lab $(BUILD)/movement
frame-data: $(BUILD)/frame_data
	@set -e; out=$$(mktemp frame-data/data.js.XXXXXX); trap 'rm -f "$$out"' EXIT; \
		$(BUILD)/frame_data > "$$out"; chmod 644 "$$out"; mv "$$out" frame-data/data.js

check-frame-data: $(BUILD)/frame_data
	python3 tools/frame_guide.py "$<"

publish-frame-data: $(BUILD)/frame_data
	python3 tools/frame_guide.py "$<" --publish

$(BUILD)/frame_data: tools/frame_data.cpp unreal/Source/FightClub/Private/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) $< unreal/Source/FightClub/Private/FightSimulation.cpp -o $@

SESSION = unreal/Source/FightClub/Private
LAB_SOURCES = tools/combat_lab.cpp $(SESSION)/CombatSession.cpp $(SESSION)/FightSimulation.cpp
$(BUILD)/combat_lab: $(LAB_SOURCES) $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -I$(SESSION) $(LAB_SOURCES) -o $@

$(BUILD)/movement: tools/movement.cpp $(SESSION)/MovementSample.h $(SESSION)/CombatSession.cpp $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SESSION)/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -O1 -I$(SESSION) $< $(SESSION)/CombatSession.cpp $(SESSION)/FightSimulation.cpp -o $@

combat-lab: $(BUILD)/combat_lab
	python3 combat/lab.py --build "$(BUILD)"
	$(MAKE) check-frame-data

$(BUILD):
	mkdir -p $@

$(BUILD)/support_mesh.h: tools/support.py assets/grappler.surface assets/striker.surface | $(BUILD)
	python3 $^ $@
