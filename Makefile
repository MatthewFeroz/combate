CXX = clang++
BUILD ?= .build
UE_ROOT ?= /Users/Shared/Epic Games/UE_5.9
ARCHIVE ?= $(CURDIR)/dist/shipping
SESSION = unreal/Source/Combate/Private
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -I$(SESSION)
SIMULATION = $(SESSION)/FightSimulation.cpp
SHARED = tools/measurements.hpp $(SIMULATION) $(wildcard engine/*.cpp engine/*.hpp engine/*.h)
LAB = tools/combat_lab.cpp $(SESSION)/CombatSession.cpp $(SIMULATION)

.PHONY: all frame-data check-frame-data combat-lab play package-mac
all: combat-lab

$(BUILD):
	mkdir -p "$@"

$(BUILD)/frame_data: tools/frame_data.cpp $(SHARED) Makefile | $(BUILD)
	$(CXX) $(CPPFLAGS) $< $(SIMULATION) -o "$@"

$(BUILD)/combat_lab: $(LAB) $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SHARED) Makefile | $(BUILD)
	$(CXX) $(CPPFLAGS) $(LAB) -o "$@"

frame-data: $(BUILD)/frame_data
	python3 tools/frame_guide.py "$<" --update

check-frame-data: $(BUILD)/frame_data
	python3 tools/frame_guide.py "$<"

combat-lab: $(BUILD)/combat_lab frame-data
	python3 combat/lab.py --build "$(BUILD)"

play: frame-data
	python3 unreal/launch.py --play

package-mac: combat-lab
	test ! -e "$(ARCHIVE)" || { echo "Choose a new output folder using ARCHIVE=/path/to/build"; exit 1; }
	python3 unreal/launch.py --engine "$(UE_ROOT)" --build-only
	bash "$(UE_ROOT)/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
		-project="$(CURDIR)/unreal/Combate.uproject" -noP4 -UbtArgs="-WaitMutex" \
		-platform=Mac -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed \
		-package -archive -archivedirectory="$(ARCHIVE)" -map=/Engine/Maps/Entry \
		-unattended -utf8output -NoCodeSign -nodebuginfo
	bash tools/package_mac.sh "$(ARCHIVE)"
