#!/bin/bash
# Rebuild.sh (Linux Clang - Full Clean + Regen + Rebuild)

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"
MAKEFILE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/gmake2"

CC_BIN="${CC:-clang}"
CXX_BIN="${CXX:-clang++}"

pause_if_interactive() {
    if [ -t 0 ] && [ -z "$CI" ]; then
        read -p "$1"
    fi
}

# Parse CLI arguments in any order
CONFIG_DISPLAY="Debug"
MAKE_CONFIG="debug"
CMAKE_BUILD_TYPE="Debug"
GRAPHICS_API="all"

for arg in "$@"; do
    arg_lower="$(echo "$arg" | tr '[:upper:]' '[:lower:]')"
    case "$arg_lower" in
        debug)
            CONFIG_DISPLAY="Debug"
            MAKE_CONFIG="debug"
            CMAKE_BUILD_TYPE="Debug"
            ;;
        release)
            CONFIG_DISPLAY="Release"
            MAKE_CONFIG="release"
            CMAKE_BUILD_TYPE="Release"
            ;;
        dist)
            CONFIG_DISPLAY="Dist"
            MAKE_CONFIG="dist"
            CMAKE_BUILD_TYPE="Release"
            ;;
        --graphics-api=*)
            GRAPHICS_API="${arg_lower#*=}"
            ;;
        dx11|opengl|vulkan|opengles|metal|all)
            GRAPHICS_API="$arg_lower"
            ;;
        -h|--help)
            echo "Usage: $0 [Debug|Release|Dist] [--graphics-api=<dx11|opengl|vulkan|opengles|metal|all>]"
            exit 0
            ;;
        *)
            echo "[ERROR] Unknown argument: $arg"
            echo "Usage: $0 [Debug|Release|Dist] [--graphics-api=<dx11|opengl|vulkan|opengles|metal|all>]"
            pause_if_interactive "Press Enter to exit..."
            exit 1
            ;;
    esac
done

case "$GRAPHICS_API" in
    dx11|opengl|vulkan|opengles|metal|all) ;;
    *)
        echo "[ERROR] Invalid --graphics-api value: $GRAPHICS_API (expected: dx11, opengl, vulkan, opengles, metal, all)"
        pause_if_interactive "Press Enter to exit..."
        exit 1
        ;;
esac

EXPECTED_STAMP="api=$GRAPHICS_API"
EXPECTED_CMAKE_STAMP="linux-clang-$CMAKE_BUILD_TYPE"

echo "[=== Rebuilding TimeEngine: Full Clean + CMake + Premake + Build (Linux Clang $CONFIG_DISPLAY) ===]"

# 1. Full Clean
echo "[🧹 Cleaning previous build artifacts, CMake, and project files...]"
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
echo "[✅ Cleanup complete.]"

# 2. Configure & Build ThirdParty Logger
echo "[≡ CMake configure/build: Logger (Clang)]"
mkdir -p "$ROOT_DIR/ThirdParty/Customizable_Logger/build"
cd "$ROOT_DIR/ThirdParty/Customizable_Logger/build" || exit 1
cmake .. -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER="$CC_BIN" -DCMAKE_CXX_COMPILER="$CXX_BIN"
if [ $? -ne 0 ]; then
    echo "[✖ Logger CMake configuration failed.]"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
cmake --build . --config "$CMAKE_BUILD_TYPE"
if [ $? -ne 0 ]; then
    echo "[✖ Logger build failed.]"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$ROOT_DIR/ThirdParty/Customizable_Logger/build/.cmake_config.stamp"

# 3. Configure & Build ThirdParty GLFW
echo "[≡ CMake configure/build: GLFW (Clang)]"
mkdir -p "$ROOT_DIR/ThirdParty/GLFW/build"
cd "$ROOT_DIR/ThirdParty/GLFW/build" || exit 1
cmake ../glfw -DGLFW_BUILD_WAYLAND=OFF -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER="$CC_BIN" -DCMAKE_CXX_COMPILER="$CXX_BIN"
if [ $? -ne 0 ]; then
    echo "[✖ GLFW CMake configuration failed.]"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
cmake --build . --config "$CMAKE_BUILD_TYPE"
if [ $? -ne 0 ]; then
    echo "[✖ GLFW build failed.]"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$ROOT_DIR/ThirdParty/GLFW/build/.cmake_config.stamp"

# 4. Locate Premake5 & Generate Makefiles
cd "$ROOT_DIR" || exit 1

PREMAKE_BIN=""
if [ -x "$ROOT_DIR/ThirdParty/Premake/Linux/premake5" ]; then
    PREMAKE_BIN="$ROOT_DIR/ThirdParty/Premake/Linux/premake5"
elif [ -x "$ROOT_DIR/ThirdParty/Premake/premake5" ]; then
    PREMAKE_BIN="$ROOT_DIR/ThirdParty/Premake/premake5"
elif command -v premake5 &> /dev/null; then
    PREMAKE_BIN="premake5"
else
    echo "[INFO] premake5 not found. Downloading Premake 5 for Linux..."
    PREMAKE_DIR="$ROOT_DIR/ThirdParty/Premake/Linux"
    mkdir -p "$PREMAKE_DIR"
    curl -sSL "https://github.com/premake/premake-core/releases/download/v5.0.0-beta4/premake-5.0.0-beta4-linux.tar.gz" | tar -xz -C "$PREMAKE_DIR"
    chmod +x "$PREMAKE_DIR/premake5" 2>/dev/null
    if [ -x "$PREMAKE_DIR/premake5" ]; then
        PREMAKE_BIN="$PREMAKE_DIR/premake5"
        echo "[SUCCESS] Downloaded premake5 to $PREMAKE_BIN"
    fi
fi

if [ -z "$PREMAKE_BIN" ]; then
    echo "[!] premake5 not found in ThirdParty/Premake/Linux/ or system PATH."
    echo "    Please install premake5 on your system or place it in ThirdParty/Premake/Linux/premake5."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" --graphics-api="$GRAPHICS_API" gmake2
if [ $? -ne 0 ]; then
    echo "[✖ Premake generation failed.]"
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

mkdir -p "$MAKEFILE_DIR"
printf '%s\n' "$EXPECTED_STAMP" > "$MAKEFILE_DIR/.premake_flags"

# 5. Full Rule Check
echo "[INFO] Running full architecture and code safety rule check..."
"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" check-rules
if [ $? -ne 0 ]; then
    echo "[ERROR] Rule check failed! Build aborted."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi
export TE_RULES_CHECKED=1

# 6. Clean + Make Build
cd "$MAKEFILE_DIR" || exit 1
if [ ! -f "Makefile" ]; then
    echo "[ERROR] Makefile not found in $MAKEFILE_DIR."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

echo "[INFO] Cleaning and building with Clang ($CONFIG_DISPLAY)..."
make config="$MAKE_CONFIG" clean CC="$CC_BIN" CXX="$CXX_BIN"

BUILD_LOG=$(mktemp)
BUILD_JOBS=$(( $(nproc 2>/dev/null || echo 4) / 2 ))
[ "$BUILD_JOBS" -lt 1 ] && BUILD_JOBS=1
[ "$BUILD_JOBS" -gt 4 ] && BUILD_JOBS=4
echo "[INFO] Using ${BUILD_JOBS} parallel build job(s) (thermal-safe cap)."
make config="$MAKE_CONFIG" -j"$BUILD_JOBS" CC="$CC_BIN" CXX="$CXX_BIN" 2>&1 | tee "$BUILD_LOG"
BUILD_STATUS=${PIPESTATUS[0]}

WARNING_COUNT=$(grep -c -i "warning:" "$BUILD_LOG" 2>/dev/null)
WARNING_COUNT=${WARNING_COUNT:-0}
ERROR_COUNT=$(grep -c -i "error:" "$BUILD_LOG" 2>/dev/null)
ERROR_COUNT=${ERROR_COUNT:-0}
rm -f "$BUILD_LOG"

echo ""
echo "=================================================="
echo "  Rebuild Summary: Clang ($CONFIG_DISPLAY)"
echo "--------------------------------------------------"
echo "  Total Warnings: $WARNING_COUNT"
echo "  Total Errors:   $ERROR_COUNT"
echo "=================================================="

if [ $BUILD_STATUS -ne 0 ]; then
    echo "[ERROR] Rebuild failed!"
    pause_if_interactive "Press Enter to exit..."
    exit $BUILD_STATUS
fi

echo "[SUCCESS] Rebuild completed successfully with Clang."
pause_if_interactive "Press Enter to continue..."
