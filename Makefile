UNAME_S := $(shell uname -s)
CXX ?= clang++
BUILD ?= .build
OUTPUT ?= dist
CPPFLAGS = -std=c++20 -O3 -ffp-contract=off -Iengine -Ivendor -I$(BUILD)
ifeq ($(UNAME_S),Darwin)
CPPFLAGS += -mmacosx-version-min=14.0
endif
DEPFLAGS = -MMD -MP
METAL = -DSOKOL_METAL -fobjc-arc -mmacosx-version-min=14.0
FRAMEWORKS = -framework Cocoa -framework Metal -framework QuartzCore -framework AudioToolbox -framework CoreAudio -framework GameController -framework CoreVideo

LINUX_GL ?= glcore
ifeq ($(LINUX_GL),gles3)
LINUX_SOKOL = -DSOKOL_GLES3
LINUX_GL_LIBS = -lGLESv2 -lEGL
else
LINUX_SOKOL = -DSOKOL_GLCORE
LINUX_GL_LIBS = -lGL
endif
LINUX_AUDIO ?= pulse
ifeq ($(LINUX_AUDIO),alsa)
LINUX_AUDIO_FLAGS = -DSAUDIO_USE_ALSA
LINUX_AUDIO_LIBS = -lasound
else
LINUX_AUDIO_FLAGS =
LINUX_AUDIO_LIBS = -lpulse-simple -lpulse
endif
LINUX_LIBS = -lX11 -lXi -lXcursor $(LINUX_GL_LIBS) $(LINUX_AUDIO_LIBS) -ldl -lpthread -lm
RENDER_LIBS = -lEGL -lGLESv2 -ldl -lpthread -lm

SHDC ?= $(BUILD)/sokol-shdc
SIM_SOURCES = engine/Body.cpp engine/MoveData.cpp engine/InputBuffer.cpp engine/Contact.cpp \
              engine/Deform.cpp engine/Fall.cpp engine/Fight.cpp engine/Footwork.cpp \
              engine/Game.cpp engine/Impact.cpp engine/Motion.cpp engine/Pose.cpp
UI_SOURCES = engine/Presentation.cpp engine/Hud.cpp engine/Debug.cpp
APP_SOURCES = engine/Render.cpp engine/Rcon.cpp engine/Sound.cpp engine/Main.cpp
SOURCES = $(SIM_SOURCES) $(UI_SOURCES) $(APP_SOURCES) engine/Backend.cpp

SIM_OBJECTS = $(patsubst engine/%.cpp,$(BUILD)/sim/%.o,$(SIM_SOURCES))
HEADLESS_UI_OBJECTS = $(BUILD)/sim/Presentation.o $(BUILD)/sim/Debug.o
MAC_OBJECTS = $(SIM_OBJECTS) $(patsubst engine/%.cpp,$(BUILD)/mac/%.o,$(UI_SOURCES) $(APP_SOURCES)) $(BUILD)/mac/Platform.o $(BUILD)/mac/Backend.o
LINUX_OBJECTS = $(SIM_OBJECTS) $(patsubst engine/%.cpp,$(BUILD)/linux/%.o,$(UI_SOURCES) $(APP_SOURCES)) $(BUILD)/linux/Platform.o $(BUILD)/linux/Backend.o
RENDER_OBJECTS = $(SIM_OBJECTS) $(BUILD)/render/Presentation.o $(BUILD)/render/Hud.o $(BUILD)/render/Debug.o $(BUILD)/render/Render.o $(BUILD)/render/Platform.o $(BUILD)/render/combate_render.o

ASSETS = $(addprefix assets/,kai.mesh kai.jpg kai_detail.jpg rook.mesh rook.jpg rook_detail.jpg \
    harbor.jpg stone.jpg wear.jpg type.bin type.png moves.json CREDITS.txt MHR-LICENSE.txt OFL.txt)
EMXX ?= $(BUILD)/emsdk/upstream/emscripten/em++
EM_PYTHON = $(firstword $(wildcard $(abspath $(BUILD))/emsdk/python/*/bin/python3))
WEBFLAGS = -DSOKOL_GLES3 --pre-js web/touch.js -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0
APP = $(OUTPUT)/Combate.app/Contents

.PHONY: all mac web lakebed frame-data linux render debug test bench clean
all: mac web
mac: $(APP)/_CodeSignature/CodeResources
web: $(OUTPUT)/index.html
linux: $(OUTPUT)/combate-linux
render: $(OUTPUT)/combate-render
debug: $(OUTPUT)/combate-debug

test: debug
	$(OUTPUT)/combate-debug test

bench: debug
	$(OUTPUT)/combate-debug bench --ticks 1200

clean:
	rm -rf $(BUILD)/sim $(BUILD)/mac $(BUILD)/linux $(BUILD)/render $(BUILD)/frame_data $(BUILD)/shaders.h $(BUILD)/support_mesh.h $(BUILD)/faultline.js $(BUILD)/capsule.mjs

frame-data: $(BUILD)/frame_data
	@set -e; out=$$(mktemp frame-data/data.js.XXXXXX); trap 'rm -f "$$out"' EXIT; \
		$(BUILD)/frame_data > "$$out"; chmod 644 "$$out"; mv "$$out" frame-data/data.js

$(BUILD)/frame_data: $(BUILD)/sim/frame_data.o $(SIM_OBJECTS)
	$(CXX) $(CPPFLAGS) $^ -pthread -o $@

$(OUTPUT)/combate-debug: $(BUILD)/sim/combate_debug.o $(SIM_OBJECTS) $(HEADLESS_UI_OBJECTS) | $(OUTPUT)
	$(CXX) $(CPPFLAGS) $^ -pthread -o $@

$(OUTPUT)/combate-linux: $(LINUX_OBJECTS) | $(OUTPUT)
	$(CXX) $(CPPFLAGS) $(LINUX_SOKOL) $(LINUX_OBJECTS) -o $@ $(LINUX_LIBS)

$(OUTPUT)/combate-render: $(RENDER_OBJECTS) | $(OUTPUT)
	$(CXX) $(CPPFLAGS) -DSOKOL_GLES3 $(RENDER_OBJECTS) -o $@ $(RENDER_LIBS)

lakebed: $(BUILD)/capsule.mjs $(BUILD)/packing/node_modules/meshoptimizer/index.js tools/lakebed.py tools/compact.mjs $(ASSETS)
	$(BUILD)/venv/bin/python tools/lakebed.py
	cd lakebed && npx --yes lakebed@0.0.41 build --target anonymous

$(BUILD)/packing/node_modules/meshoptimizer/index.js:
	npm install --prefix $(BUILD)/packing --no-save --ignore-scripts --no-package-lock --no-audit --no-fund meshoptimizer@1.3.0

$(BUILD)/capsule.mjs: $(SOURCES) $(wildcard engine/*.hpp) web/Platform.cpp web/touch.js $(BUILD)/shaders.h $(BUILD)/support_mesh.h Makefile
	$(if $(EM_PYTHON),EMSDK_PYTHON="$(EM_PYTHON)") $(EMXX) $(CPPFLAGS) $(filter-out -sSINGLE_FILE%,$(WEBFLAGS)) -sMODULARIZE -sEXPORT_NAME=createFaultline -sEXPORTED_RUNTIME_METHODS=FS -sDYNAMIC_EXECUTION=0 $(SOURCES) web/Platform.cpp -o $@

$(APP)/_CodeSignature/CodeResources: $(MAC_OBJECTS) $(ASSETS) mac/Info.plist assets/Faultline.icns Makefile
	mkdir -p $(APP)/Resources/assets $(APP)/MacOS
	$(CXX) $(METAL) $(MAC_OBJECTS) -o $(APP)/MacOS/Combate $(FRAMEWORKS)
	cp mac/Info.plist $(APP)
	cp assets/Faultline.icns $(APP)/Resources
	cp $(ASSETS) $(APP)/Resources/assets
	codesign --force --sign - $(OUTPUT)/Combate.app

$(BUILD)/faultline.js: $(SOURCES) $(wildcard engine/*.hpp) web/Platform.cpp web/touch.js $(BUILD)/shaders.h $(BUILD)/support_mesh.h $(ASSETS) Makefile
	$(if $(EM_PYTHON),EMSDK_PYTHON="$(EM_PYTHON)") $(EMXX) $(CPPFLAGS) $(WEBFLAGS) $(SOURCES) web/Platform.cpp $(addprefix --embed-file ,$(ASSETS)) -o $@

$(OUTPUT)/index.html: $(BUILD)/faultline.js web/shell.html tools/package.py | $(OUTPUT)
	python3 tools/package.py $< $@

$(BUILD) $(BUILD)/sim $(BUILD)/mac $(BUILD)/linux $(BUILD)/render $(OUTPUT):
	mkdir -p $@

$(BUILD)/shaders.h: engine/Stage.glsl | $(BUILD)
	$(SHDC) -i $< -o $@ -l metal_macos:glsl430:glsl300es

$(BUILD)/support_mesh.h: tools/support.py assets/kai.mesh assets/rook.mesh | $(BUILD)
	python3 $^ $@

# Platform-independent simulation & headless UI objects
$(BUILD)/sim/Deform.o: $(BUILD)/support_mesh.h
$(BUILD)/sim/%.o: engine/%.cpp | $(BUILD)/sim
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -Wall -Wextra -c $< -o $@

$(BUILD)/sim/frame_data.o: tools/frame_data.cpp | $(BUILD)/sim
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -Wall -Wextra -c $< -o $@

$(BUILD)/sim/combate_debug.o: tools/combate_debug.cpp | $(BUILD)/sim
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -Wall -Wextra -c $< -o $@

# macOS Metal client objects
$(BUILD)/mac/Render.o: $(BUILD)/shaders.h
$(BUILD)/mac/Platform.o: mac/Platform.mm | $(BUILD)/mac
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(METAL) -c $< -o $@
$(BUILD)/mac/Backend.o: engine/Backend.cpp | $(BUILD)/mac
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(METAL) -x objective-c++ -c $< -o $@
$(BUILD)/mac/%.o: engine/%.cpp | $(BUILD)/mac
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(METAL) -Wall -Wextra -c $< -o $@

# Linux X11 + OpenGL/GLES3 native client objects
$(BUILD)/linux/Render.o: $(BUILD)/shaders.h
$(BUILD)/linux/Platform.o: linux/Platform.cpp | $(BUILD)/linux
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(LINUX_SOKOL) -Wall -Wextra -c $< -o $@
$(BUILD)/linux/Backend.o: engine/Backend.cpp | $(BUILD)/linux
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(LINUX_SOKOL) $(LINUX_AUDIO_FLAGS) -c $< -o $@
$(BUILD)/linux/%.o: engine/%.cpp | $(BUILD)/linux
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) $(LINUX_SOKOL) $(LINUX_AUDIO_FLAGS) -Wall -Wextra -c $< -o $@

# Linux headless EGL/GLES3 offscreen renderer objects (no X11/PulseAudio)
$(BUILD)/render/Render.o: $(BUILD)/shaders.h
$(BUILD)/render/Platform.o: linux/Platform.cpp | $(BUILD)/render
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -DSOKOL_GLES3 -Wall -Wextra -c $< -o $@
$(BUILD)/render/combate_render.o: tools/combate_render.cpp | $(BUILD)/render
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -DSOKOL_GLES3 -Wall -Wextra -c $< -o $@
$(BUILD)/render/%.o: engine/%.cpp | $(BUILD)/render
	$(CXX) $(CPPFLAGS) $(DEPFLAGS) -DSOKOL_GLES3 -Wall -Wextra -c $< -o $@

-include $(wildcard $(BUILD)/sim/*.d $(BUILD)/mac/*.d $(BUILD)/linux/*.d $(BUILD)/render/*.d)
