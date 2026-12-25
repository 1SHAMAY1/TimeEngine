#!/bin/bash
# Rebuild.sh (Mac Makefiles) - Full Clean + ThirdParty + Premake + Full Rule Check + Clean Rebuild

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"

pause_if_interactive() {
    if [ -t 0 ] && [ -z "$CI" ]; then
        read -p "${1:-Press Enter to continue...}"
    fi
}

usage() {
    echo "Usage: $(basename "$0") [Debug|Release|Dist] [--graphics-api=<api>] [--ui-backend=<backend>]"
    echo "  Config:         Debug (default), Release, Dist (case-insensitive)"
    echo "  --graphics-api: dx11 | opengl | vulkan | opengles | metal | all (default: all)"
    echo "  --ui-backend:   all (default) | imgui | forgeui"
}

CONFIG_RAW="Debug"
MAKE_CONFIG="debug"
CMAKE_BUILD_TYPE="Debug"
GRAPHICS_API="all"
UI_BACKEND="all"

for arg in "$@"; do
    arg_lower="$(printf '%s' "$arg" | tr '[:upper:]' '[:lower:]')"
    case "$arg_lower" in
        -h|--help)
            usage
            exit 0
            ;;
        debug)
            CONFIG_RAW="Debug"
            MAKE_CONFIG="debug"
            CMAKE_BUILD_TYPE="Debug"
            ;;
        release)
            CONFIG_RAW="Release"
            MAKE_CONFIG="release"
            CMAKE_BUILD_TYPE="Release"
            ;;
        dist)
            CONFIG_RAW="Dist"
            MAKE_CONFIG="dist"
            CMAKE_BUILD_TYPE="Release"
            ;;
        --graphics-api=*)
            GRAPHICS_API="${arg_lower#*=}"
            ;;
        dx11|opengl|vulkan|opengles|metal|all)
            GRAPHICS_API="$arg_lower"
            ;;
        --ui-backend=*)
            UI_BACKEND="${arg_lower#*=}"
            ;;
        imgui|forgeui)
            UI_BACKEND="$arg_lower"
            ;;
        *)
            echo "[ERROR] Unknown argument: $arg"
            usage
            pause_if_interactive "Press Enter to exit..."
            exit 1
            ;;
    esac
done

case "$GRAPHICS_API" in
    dx11|opengl|vulkan|opengles|metal|all) ;;
    *)
        echo "[ERROR] Invalid --graphics-api value: $GRAPHICS_API"
        usage
        pause_if_interactive "Press Enter to exit..."
        exit 1
        ;;
esac

case "$UI_BACKEND" in
    all|imgui|forgeui) ;;
    *)
        echo "[ERROR] Invalid --ui-backend value: $UI_BACKEND"
        usage
        pause_if_interactive "Press Enter to exit..."
        exit 1
        ;;
esac

echo "[=== Rebuilding TimeEngine (Mac Makefiles | Config: $CONFIG_RAW | Graphics: $GRAPHICS_API | UI: $UI_BACKEND) ===]"

# Locate premake5 upfront
PREMAKE_BIN=""
if [ -x "$ROOT_DIR/ThirdParty/Premake/Mac/premake5" ]; then
    PREMAKE_BIN="$ROOT_DIR/ThirdParty/Premake/Mac/premake5"
elif [ -x "$ROOT_DIR/ThirdParty/Premake/premake5" ]; then
    PREMAKE_BIN="$ROOT_DIR/ThirdParty/Premake/premake5"
elif command -v premake5 >/dev/null 2>&1; then
    PREMAKE_BIN="premake5"
fi

if [ -z "$PREMAKE_BIN" ]; then
    echo "[ERROR] premake5 not found in ThirdParty/Premake/ or system PATH."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 1. Full Clean
echo "[INFO] Cleaning previous build artifacts, CMake, and project files..."
rm -rf "$ROOT_DIR/Artifacts/Bin"
rm -rf "$ROOT_DIR/Artifacts/Intermediate"
rm -rf "$ROOT_DIR/ThirdParty/Customizable_Logger/build"
rm -rf "$ROOT_DIR/ThirdParty/Customizable_Logger/bin"
rm -rf "$ROOT_DIR/ThirdParty/Customizable_Logger/lib"
rm -f "$ROOT_DIR/ThirdParty/Customizable_Logger/CMakeCache.txt"
rm -rf "$ROOT_DIR/ThirdParty/Customizable_Logger/CMakeFiles"
rm -f "$ROOT_DIR/ThirdParty/Customizable_Logger/Makefile"
rm -f "$ROOT_DIR/ThirdParty/Customizable_Logger/cmake_install.cmake"
rm -rf "$ROOT_DIR/ThirdParty/GLFW/build"
rm -rf "$ROOT_DIR/ThirdParty/bin"
rm -f "$ROOT_DIR/ThirdParty/GLFW/CMakeCache.txt"
rm -rf "$ROOT_DIR/ThirdParty/GLFW/CMakeFiles"
rm -f "$ROOT_DIR/ThirdParty/GLFW/Makefile"
rm -f "$ROOT_DIR/ThirdParty/GLFW/cmake_install.cmake"
find "$ROOT_DIR" -type f \( -name "*.sln" -o -name "*.vcxproj" -o -name "*.vcxproj.filters" -o -name "*.vcxproj.user" -o -name "Makefile" -o -name "*.make" \) -delete
rm -rf "$ROOT_DIR/.vs"
rm -rf "$ROOT_DIR"/*.xcodeproj
rm -rf "$ROOT_DIR"/*.xcworkspace
echo "[INFO] Cleanup complete."

# 2. Configure & build ThirdParty: Customizable_Logger
echo "[INFO] CMake configure/build: Customizable_Logger..."
mkdir -p "$ROOT_DIR/ThirdParty/Customizable_Logger/build"
(
    cd "$ROOT_DIR/ThirdParty/Customizable_Logger/build" && \
    cmake .. -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ && \
    cmake --build . --config "$CMAKE_BUILD_TYPE"
)
if [ $? -ne 0 ]; then
    echo "[ERROR] Logger CMake configure/build failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 2b. Configure & build ThirdParty: GLFW
echo "[INFO] CMake configure/build: GLFW..."
mkdir -p "$ROOT_DIR/ThirdParty/GLFW/build"
(
    cd "$ROOT_DIR/ThirdParty/GLFW/build" && \
    cmake ../glfw -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ && \
    cmake --build . --config "$CMAKE_BUILD_TYPE"
)
if [ $? -ne 0 ]; then
    echo "[ERROR] GLFW CMake configure/build failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 3. Run Premake
cd "$ROOT_DIR"
MAKEFILE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/gmake2"
STAMP_FILE="$MAKEFILE_DIR/.premake_args.stamp"

echo "[INFO] Generating GNU Makefiles with Premake (Graphics API: $GRAPHICS_API, UI Backend: $UI_BACKEND)..."
"$PREMAKE_BIN" --graphics-api="$GRAPHICS_API" --ui-backend="$UI_BACKEND" gmake2 --file="$ROOT_DIR/Premake5.lua"
if [ $? -ne 0 ]; then
    echo "[ERROR] Premake generation failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
mkdir -p "$MAKEFILE_DIR"
printf '%s\n' "graphics-api=$GRAPHICS_API|ui-backend=$UI_BACKEND" > "$STAMP_FILE"

if [ ! -f "$MAKEFILE_DIR/Makefile" ]; then
    echo "[ERROR] Makefile not found in $MAKEFILE_DIR after Premake."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 4. Run Full Rule Check
echo "[INFO] Running full architecture and code safety rule check..."
"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" check-rules
if [ $? -ne 0 ]; then
    echo "[ERROR] Rule check failed! Rebuild aborted."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 5. Full Clean + Rebuild
echo "[INFO] Running make clean + build (config=$MAKE_CONFIG)..."
make -C "$MAKEFILE_DIR" config="$MAKE_CONFIG" clean
if [ $? -ne 0 ]; then
    echo "[ERROR] make clean failed!"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

make -C "$MAKEFILE_DIR" config="$MAKE_CONFIG" -j"$(sysctl -n hw.ncpu)" CC="${CC:-clang}" CXX="${CXX:-clang++}"
if [ $? -ne 0 ]; then
    echo "[ERROR] Rebuild failed!"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

echo ""
echo "[SUCCESS] Rebuild completed successfully."
pause_if_interactive "Press Enter to continue..."
