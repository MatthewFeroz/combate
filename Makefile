CXX = clang++
PYTHON ?= $(shell command -v python3.15 || command -v python3)
BUILD = .build
OUTPUT ?= dist
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -Ivendor -I$(BUILD)
METAL = -DSOKOL_METAL -fobjc-arc -mmacosx-version-min=14.0
FRAMEWORKS = -framework Cocoa -framework Metal -framework QuartzCore -framework AudioToolbox -framework CoreAudio -framework GameController -framework CoreVideo
SHDC ?= $(BUILD)/sokol-shdc
SOURCES = $(wildcard engine/*.cpp)
OBJECTS = $(patsubst engine/%.cpp,$(BUILD)/%.o,$(SOURCES)) $(BUILD)/Platform.o
ASSETS = $(addprefix assets/,kai.mesh kai.jpg kai_detail.jpg rook.mesh rook.jpg rook_detail.jpg \
    harbor.jpg stone.jpg wear.jpg type.bin type.png CREDITS.txt MHR-LICENSE.txt OFL.txt)
EMXX ?= $(BUILD)/emsdk/upstream/emscripten/em++
EM_PYTHON = $(firstword $(wildcard $(abspath $(BUILD))/emsdk/python/*/bin/python3))
WEBFLAGS = -DSOKOL_GLES3 --pre-js web/touch.js -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0
APP = $(OUTPUT)/FightClub.app/Contents

.PHONY: all mac web lakebed frame-data check-frame-data publish-frame-data combat-lab debug test move-data
all: mac web
mac: $(APP)/_CodeSignature/CodeResources
web: $(OUTPUT)/index.html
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

LAB_SOURCES = tools/combat_lab.cpp $(SESSION)/CombatSession.cpp $(SESSION)/ExchangeFormat.cpp $(SESSION)/FightSimulation.cpp
$(BUILD)/combat_lab: $(LAB_SOURCES) $(SESSION)/ExchangeFormat.h $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -I$(SESSION) $(LAB_SOURCES) -o $@

$(BUILD)/movement: tools/movement.cpp $(SESSION)/MovementSample.h $(SESSION)/CombatSession.cpp $(SESSION)/CombatSession.h $(SESSION)/CombatDrill.h $(SESSION)/FightSimulation.cpp $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) $(BUILD)/support_mesh.h Makefile
	$(CXX) $(CPPFLAGS) -O1 -I$(SESSION) $< $(SESSION)/CombatSession.cpp $(SESSION)/FightSimulation.cpp -o $@

combat-lab: $(BUILD)/combat_lab
	"$(PYTHON)" combat/lab.py --build "$(BUILD)"
	$(MAKE) check-frame-data

lakebed: $(BUILD)/capsule.mjs $(BUILD)/packing/node_modules/meshoptimizer/index.js tools/lakebed.py tools/compact.mjs $(ASSETS)
	$(BUILD)/venv/bin/python tools/lakebed.py
	cd lakebed && npx --yes lakebed@0.0.41 build --target anonymous

$(BUILD)/packing/node_modules/meshoptimizer/index.js:
	npm install --prefix $(BUILD)/packing --no-save --ignore-scripts --no-package-lock --no-audit --no-fund meshoptimizer@1.3.0

$(BUILD)/capsule.mjs: $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) web/Platform.cpp web/touch.js $(BUILD)/shaders.h $(BUILD)/support_mesh.h Makefile
	$(if $(EM_PYTHON),EMSDK_PYTHON="$(EM_PYTHON)") $(EMXX) $(CPPFLAGS) $(filter-out -sSINGLE_FILE%,$(WEBFLAGS)) -sMODULARIZE -sEXPORT_NAME=createFaultline -sEXPORTED_RUNTIME_METHODS=FS -sDYNAMIC_EXECUTION=0 $(SOURCES) web/Platform.cpp -o $@

$(APP)/_CodeSignature/CodeResources: $(OBJECTS) $(ASSETS) mac/Info.plist assets/Faultline.icns Makefile
	mkdir -p $(APP)/Resources/assets $(APP)/MacOS
	$(CXX) $(METAL) $(OBJECTS) -o $(APP)/MacOS/FightClub $(FRAMEWORKS)
	cp mac/Info.plist $(APP)
	cp assets/Faultline.icns $(APP)/Resources
	cp $(ASSETS) $(APP)/Resources/assets
	codesign --force --sign - $(OUTPUT)/FightClub.app

$(BUILD)/faultline.js: $(SOURCES) $(wildcard engine/*.hpp engine/*.inl) web/Platform.cpp web/touch.js $(BUILD)/shaders.h $(BUILD)/support_mesh.h $(ASSETS) Makefile
	$(if $(EM_PYTHON),EMSDK_PYTHON="$(EM_PYTHON)") $(EMXX) $(CPPFLAGS) $(WEBFLAGS) $(SOURCES) web/Platform.cpp $(addprefix --embed-file ,$(ASSETS)) -o $@

$(OUTPUT)/index.html: $(BUILD)/faultline.js web/shell.html tools/package.py
	mkdir -p $(OUTPUT)
	"$(PYTHON)" tools/package.py $< $@

$(BUILD):
	mkdir -p $@

$(BUILD)/shaders.h: engine/Stage.glsl | $(BUILD)
	$(SHDC) -i $< -o $@ -l metal_macos:glsl300es

$(BUILD)/Render.o: $(BUILD)/shaders.h
$(BUILD)/support_mesh.h: tools/support.py assets/grappler.surface assets/striker.surface | $(BUILD)
	"$(PYTHON)" $^ $@

$(BUILD)/SupportMesh.o: $(BUILD)/support_mesh.h
$(BUILD)/Platform.o: mac/Platform.mm engine/Platform.hpp engine/Fight.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(METAL) -c $< -o $@
$(BUILD)/Backend.o: engine/Backend.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(METAL) -x objective-c++ -c $< -o $@

$(BUILD)/%.o: engine/%.cpp $(wildcard engine/*.hpp engine/*.inl) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(METAL) -Wall -Wextra -c $< -o $@
