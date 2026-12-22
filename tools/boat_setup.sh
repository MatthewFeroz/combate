#!/usr/bin/env bash
# Bootstrap Ubuntu Linux (boat.dev VMs, CI, Docker, desktop) to build & debug Combate natively.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BUILD="${BUILD:-.build}"
OUTPUT="${OUTPUT:-dist}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"
mkdir -p "$BUILD" "$OUTPUT"

echo "[combate-setup] Root: $ROOT (arch=$(uname -m), jobs=$JOBS)"

# 1. Install Ubuntu system dependencies if missing
need_apt=0
for hdr in /usr/include/X11/Xlib.h /usr/include/X11/extensions/XInput2.h /usr/include/X11/Xcursor/Xcursor.h \
           /usr/include/GL/gl.h /usr/include/EGL/egl.h /usr/include/GLES3/gl3.h /usr/include/pulse/simple.h; do
    if [ ! -f "$hdr" ]; then
        need_apt=1
        break
    fi
done
if ! command -v clang++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1; then
    need_apt=1
fi
if ! command -v make >/dev/null 2>&1; then
    need_apt=1
fi

if [ "$need_apt" = "1" ]; then
    echo "[combate-setup] Installing Linux build, X11, EGL/GLES3, Mesa & audio dev packages..."
    SUDO=""
    if [ "$(id -u)" -ne 0 ] && command -v sudo >/dev/null 2>&1; then
        SUDO="sudo"
    fi
    $SUDO apt-get update -qq
    DEBIAN_FRONTEND=noninteractive $SUDO apt-get install -y -qq \
        clang g++ make python3 curl ca-certificates \
        libx11-dev libxi-dev libxcursor-dev \
        libgl-dev libgles-dev libegl-dev libgl1-mesa-dri mesa-utils \
        libpulse-dev libasound2-dev xvfb x11-utils
fi

# Choose compiler (prefer clang++ for matching FP/warnings with macOS, fallback to g++)
if command -v clang++ >/dev/null 2>&1; then
    COMPILER="clang++"
else
    COMPILER="g++"
fi
echo "[combate-setup] Using compiler: $COMPILER ($($COMPILER --version | head -n 1))"

# 2. Fetch Linux sokol-shdc matching vendor/sokol_gfx.h if not already present
SHDC="$BUILD/sokol-shdc"
if [ ! -x "$SHDC" ] || ! "$SHDC" --help >/dev/null 2>&1; then
    ARCH="$(uname -m)"
    case "$ARCH" in
        x86_64|amd64) SHDC_SUB="linux" ;;
        aarch64|arm64) SHDC_SUB="linux_arm64" ;;
        *) echo "[combate-setup] Unsupported Linux arch for sokol-shdc: $ARCH" >&2; exit 1 ;;
    esac
    SHDC_URL="https://raw.githubusercontent.com/floooh/sokol-tools-bin/master/bin/${SHDC_SUB}/sokol-shdc"
    echo "[combate-setup] Downloading sokol-shdc from $SHDC_URL ..."
    curl -fsSL "$SHDC_URL" -o "$SHDC"
    chmod +x "$SHDC"
fi
echo "[combate-setup] sokol-shdc ready: $SHDC"

# 3. Build headless CLI debugger, frame_data, native X11 Linux client, and pure headless EGL renderer
echo "[combate-setup] Building debug, frame_data, linux, render with -j$JOBS ..."
make -j"$JOBS" CXX="$COMPILER" BUILD="$BUILD" OUTPUT="$OUTPUT" SHDC="$SHDC" \
    debug "$BUILD/frame_data" linux render

# 4. Run GameTests & quick benchmark verification
echo "[combate-setup] Running GameTest suite..."
"$OUTPUT/combate-debug" test
echo "[combate-setup] Setup complete! Binaries in $OUTPUT/:"
ls -lh "$OUTPUT/combate-debug" "$OUTPUT/combate-linux" "$OUTPUT/combate-render" "$BUILD/frame_data"
