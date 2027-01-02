#!/bin/bash
# Rebuild.sh (Mac Xcode) - Full Clean + ThirdParty + Premake + Full Rule Check + Clean Rebuild + App Packaging

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"

pause_if_interactive() {
    if [ -t 0 ] && [ -z "$CI" ]; then
        read -p "${1:-Press Enter to continue...}"
    fi
}

usage() {
    echo "Usage: $(basename "$0") [Debug|Release|Dist] [--graphics-api=<api>]"
    echo "  Config:         Debug (default), Release, Dist (case-insensitive)"
    echo "  --graphics-api: dx11 | opengl | vulkan | opengles | metal | all (default: all)"
}

XCODE_CONFIG="Debug"
CMAKE_BUILD_TYPE="Debug"
GRAPHICS_API="all"

for arg in "$@"; do
    arg_lower="$(printf '%s' "$arg" | tr '[:upper:]' '[:lower:]')"
    case "$arg_lower" in
        -h|--help)
            usage
            exit 0
            ;;
        debug)
            XCODE_CONFIG="Debug"
            CMAKE_BUILD_TYPE="Debug"
            ;;
        release)
            XCODE_CONFIG="Release"
            CMAKE_BUILD_TYPE="Release"
            ;;
        dist)
            XCODE_CONFIG="Dist"
            CMAKE_BUILD_TYPE="Release"
            ;;
        --graphics-api=*)
            GRAPHICS_API="${arg_lower#*=}"
            ;;
        dx11|opengl|vulkan|opengles|metal|all)
            GRAPHICS_API="$arg_lower"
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

CURRENT_STAMP="api=$GRAPHICS_API"
EXPECTED_CMAKE_STAMP="mac-xcode-$CMAKE_BUILD_TYPE"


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
    cmake .. -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON && \
    cmake --build . --config "$CMAKE_BUILD_TYPE"
)
if [ $? -ne 0 ]; then
    echo "[ERROR] Logger CMake configure/build failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$ROOT_DIR/ThirdParty/Customizable_Logger/build/.cmake_config.stamp"

# 2b. Configure & build ThirdParty: GLFW
echo "[INFO] CMake configure/build: GLFW..."
mkdir -p "$ROOT_DIR/ThirdParty/GLFW/build"
(
    cd "$ROOT_DIR/ThirdParty/GLFW/build" && \
    cmake ../glfw -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON && \
    cmake --build . --config "$CMAKE_BUILD_TYPE"
)
if [ $? -ne 0 ]; then
    echo "[ERROR] GLFW CMake configure/build failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$ROOT_DIR/ThirdParty/GLFW/build/.cmake_config.stamp"

# 3. Run Premake
cd "$ROOT_DIR"
XCODE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/xcode4"
STAMP_FILE="$XCODE_DIR/.premake_args.stamp"

"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" --graphics-api="$GRAPHICS_API" xcode4
if [ $? -ne 0 ]; then
    echo "[ERROR] Premake generation failed."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
mkdir -p "$XCODE_DIR"
printf '%s\n' "$CURRENT_STAMP" > "$STAMP_FILE"

WORKSPACE_FILE="$(find "$XCODE_DIR" -maxdepth 1 -name "*.xcworkspace" | head -n 1)"
if [ -z "$WORKSPACE_FILE" ]; then
    echo "[ERROR] Xcode Workspace not found in $XCODE_DIR after Premake."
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
export TE_RULES_CHECKED=1

# 5. Full Clean + Rebuild
BUILD_JOBS=$(( $(sysctl -n hw.ncpu 2>/dev/null || echo 4) / 2 ))
[ "$BUILD_JOBS" -lt 1 ] && BUILD_JOBS=1
[ "$BUILD_JOBS" -gt 4 ] && BUILD_JOBS=4
echo "[INFO] Running xcodebuild clean build ($XCODE_CONFIG, ${BUILD_JOBS} parallel job(s))..."
if [ -z "${DEVELOPER_DIR:-}" ] && [ -d "/Applications/Xcode.app/Contents/Developer" ]; then
    export DEVELOPER_DIR="/Applications/Xcode.app/Contents/Developer"
fi
xcodebuild -workspace "$WORKSPACE_FILE" -scheme TimeEditor -configuration "$XCODE_CONFIG" -jobs "$BUILD_JOBS" -parallelizeTargets clean build
if [ $? -ne 0 ]; then
    echo "[ERROR] Rebuild failed!"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

echo "[INFO] Packaging dylibs and resources into TimeEditor.app..."
BUILD_DIR="$(find "$ROOT_DIR/Artifacts/Bin" -type d -path "*/${XCODE_CONFIG}-*/TimeEditor" | head -n 1)"
ENGINE_DIR="$(find "$ROOT_DIR/Artifacts/Bin" -type d -path "*/${XCODE_CONFIG}-*/Engine" | head -n 1)"
VELOX_DIR="$(find "$ROOT_DIR/Artifacts/Bin" -type d -path "*/${XCODE_CONFIG}-*/Velox" | head -n 1)"

if [ -n "$BUILD_DIR" ] && [ -d "$BUILD_DIR/TimeEditor.app" ]; then
    mkdir -p "$BUILD_DIR/TimeEditor.app/Contents/MacOS"
    if [ -n "$ENGINE_DIR" ] && [ -f "$ENGINE_DIR/libEngine.dylib" ]; then
        cp -f "$ENGINE_DIR/libEngine.dylib" "$BUILD_DIR/TimeEditor.app/Contents/MacOS/"
    fi
    if [ -n "$VELOX_DIR" ] && [ -f "$VELOX_DIR/libVelox.dylib" ]; then
        cp -f "$VELOX_DIR/libVelox.dylib" "$BUILD_DIR/TimeEditor.app/Contents/MacOS/"
    fi
    if [ -d "$ROOT_DIR/Resources" ]; then
        cp -R "$ROOT_DIR/Resources" "$BUILD_DIR/TimeEditor.app/Contents/"
    fi
    codesign --force --deep --sign - "$BUILD_DIR/TimeEditor.app" 2>/dev/null || true
fi

echo ""
echo "[SUCCESS] Rebuild completed successfully."
pause_if_interactive "Press Enter to continue..."
