#!/bin/bash
# Build.sh (Linux Clang - Incremental Build)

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
UI_BACKEND="all"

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
        --ui-backend=*)
            UI_BACKEND="${arg_lower#*=}"
            ;;
        imgui|forgeui)
            UI_BACKEND="$arg_lower"
            ;;
        -h|--help)
            echo "Usage: $0 [Debug|Release|Dist] [--graphics-api=<dx11|opengl|vulkan|opengles|metal|all>] [--ui-backend=<all|imgui|forgeui>]"
            exit 0
            ;;
        *)
            echo "[ERROR] Unknown argument: $arg"
            echo "Usage: $0 [Debug|Release|Dist] [--graphics-api=<dx11|opengl|vulkan|opengles|metal|all>] [--ui-backend=<all|imgui|forgeui>]"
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

case "$UI_BACKEND" in
    all|imgui|forgeui) ;;
    *)
        echo "[ERROR] Invalid --ui-backend value: $UI_BACKEND (expected: all, imgui, forgeui)"
        pause_if_interactive "Press Enter to exit..."
        exit 1
        ;;
esac

echo "[=== Building TimeEngine (Linux Clang $CONFIG_DISPLAY) ===]"
echo "[INFO] Compiler: CC=$CC_BIN CXX=$CXX_BIN | Graphics API: $GRAPHICS_API | UI Backend: $UI_BACKEND"

# 1. Incremental ThirdParty Dependencies (rebuild if missing or config/toolchain changed)
EXPECTED_CMAKE_STAMP="linux-clang-$CMAKE_BUILD_TYPE"
LOGGER_BUILD_DIR="$ROOT_DIR/ThirdParty/Customizable_Logger/build"
LOGGER_LIB="$LOGGER_BUILD_DIR/lib/libCustomizable_Logger.a"
LOGGER_STAMP="$LOGGER_BUILD_DIR/.cmake_config.stamp"
SAVED_LOGGER_STAMP=""
[ -f "$LOGGER_STAMP" ] && SAVED_LOGGER_STAMP="$(cat "$LOGGER_STAMP")"
if [ ! -f "$LOGGER_LIB" ] || [ "$SAVED_LOGGER_STAMP" != "$EXPECTED_CMAKE_STAMP" ]; then
    echo "[≡ CMake configure/build: Logger ($EXPECTED_CMAKE_STAMP)]"
    rm -rf "$LOGGER_BUILD_DIR"
    mkdir -p "$LOGGER_BUILD_DIR"
    cd "$LOGGER_BUILD_DIR" || exit 1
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
    printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$LOGGER_STAMP"
else
    echo "[INFO] ThirdParty Logger already built ($EXPECTED_CMAKE_STAMP); skipping."
fi

GLFW_BUILD_DIR="$ROOT_DIR/ThirdParty/GLFW/build"
GLFW_LIB="$GLFW_BUILD_DIR/src/libglfw3.a"
GLFW_STAMP="$GLFW_BUILD_DIR/.cmake_config.stamp"
SAVED_GLFW_STAMP=""
[ -f "$GLFW_STAMP" ] && SAVED_GLFW_STAMP="$(cat "$GLFW_STAMP")"
if [ ! -f "$GLFW_LIB" ] || [ "$SAVED_GLFW_STAMP" != "$EXPECTED_CMAKE_STAMP" ]; then
    echo "[≡ CMake configure/build: GLFW ($EXPECTED_CMAKE_STAMP)]"
    rm -rf "$GLFW_BUILD_DIR"
    mkdir -p "$GLFW_BUILD_DIR"
    cd "$GLFW_BUILD_DIR" || exit 1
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
    printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$GLFW_STAMP"
else
    echo "[INFO] ThirdParty GLFW already built ($EXPECTED_CMAKE_STAMP); skipping."
fi

# Locate Premake5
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
    curl -sSL "https://github.com/premake/premake-core/releases/download/v5.0.0-beta4/premake-v5.0.0-beta4-linux.tar.gz" | tar -xz -C "$PREMAKE_DIR"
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

# 2. Genuine Incremental Premake Regeneration Check
NEED_PREMAKE=0
PREMAKE_REASON=""
STAMP_FILE="$MAKEFILE_DIR/.premake_flags"
EXPECTED_STAMP="graphics-api=${GRAPHICS_API};ui-backend=${UI_BACKEND}"

if [ ! -f "$MAKEFILE_DIR/Makefile" ]; then
    NEED_PREMAKE=1
    PREMAKE_REASON="Makefile is missing"
elif [ ! -f "$STAMP_FILE" ] || [ "$(cat "$STAMP_FILE" 2>/dev/null)" != "$EXPECTED_STAMP" ]; then
    NEED_PREMAKE=1
    PREMAKE_REASON="Premake flags changed or stamp missing ($EXPECTED_STAMP)"
elif ! command -v git &> /dev/null || ! git -C "$ROOT_DIR" rev-parse --is-inside-work-tree &> /dev/null; then
    NEED_PREMAKE=1
    PREMAKE_REASON="git unavailable; regenerating safely"
else
    GIT_STATUS_OUT="$(git -C "$ROOT_DIR" -c core.quotepath=false status --porcelain -uall 2>/dev/null)"
    if [ $? -ne 0 ]; then
        NEED_PREMAKE=1
        PREMAKE_REASON="git status failed; regenerating safely"
    elif [ -n "$GIT_STATUS_OUT" ]; then
        while IFS= read -r line; do
            [ -z "$line" ] && continue
            xy="${line:0:2}"
            file_path="${line:3}"
            file_path="${file_path#\"}"
            file_path="${file_path%\"}"
            if [[ "$file_path" =~ (^|/)Premake5\.lua$ ]] || [[ "$file_path" == Scripts/Premake/* ]]; then
                NEED_PREMAKE=1
                PREMAKE_REASON="Premake configuration changed ($file_path)"
                break
            fi
            if [[ "$xy" == *[A\?DR]* ]]; then
                if [[ "$file_path" =~ \.(cpp|hpp|h|c|inl)(\"|$) ]] || [[ "$file_path" =~ \.(cpp|hpp|h|c|inl)\ -\> ]]; then
                    NEED_PREMAKE=1
                    PREMAKE_REASON="Source file list changed ($xy $file_path)"
                    break
                fi
            fi
        done <<< "$GIT_STATUS_OUT"
    fi
fi

if [ "$NEED_PREMAKE" -eq 1 ]; then
    echo "[≡ Generating Makefiles with Premake ($PREMAKE_REASON)...]"
    cd "$ROOT_DIR" || exit 1
    "$PREMAKE_BIN" --graphics-api="$GRAPHICS_API" --ui-backend="$UI_BACKEND" gmake2 --file="$ROOT_DIR/Premake5.lua"
    if [ $? -ne 0 ]; then
        echo "[✖ Premake generation failed.]"
        pause_if_interactive "Press Enter to exit..."
        exit 1
    fi
    mkdir -p "$MAKEFILE_DIR"
    printf '%s\n' "$EXPECTED_STAMP" > "$STAMP_FILE"
else
    echo "[INFO] Makefiles are up to date; skipping Premake regeneration."
fi

# 3. Incremental Rule Check (changed files only)
echo "[INFO] Running incremental architecture and code safety rule check..."
cd "$ROOT_DIR" || exit 1
"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" --changed-only check-rules
if [ $? -ne 0 ]; then
    echo "[ERROR] Rule check failed! Build aborted."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 4. Incremental Make Build
cd "$MAKEFILE_DIR" || exit 1
if [ ! -f "Makefile" ]; then
    echo "[ERROR] Makefile not found in $MAKEFILE_DIR."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

echo "[INFO] Running incremental make with Clang ($CONFIG_DISPLAY)..."
BUILD_LOG=$(mktemp)
make config="$MAKE_CONFIG" -j$(nproc 2>/dev/null || echo 2) CC="$CC_BIN" CXX="$CXX_BIN" 2>&1 | tee "$BUILD_LOG"
BUILD_STATUS=${PIPESTATUS[0]}

WARNING_COUNT=$(grep -c -i "warning:" "$BUILD_LOG" 2>/dev/null)
WARNING_COUNT=${WARNING_COUNT:-0}
ERROR_COUNT=$(grep -c -i "error:" "$BUILD_LOG" 2>/dev/null)
ERROR_COUNT=${ERROR_COUNT:-0}
rm -f "$BUILD_LOG"

echo ""
echo "=================================================="
echo "  Build Summary: Clang ($CONFIG_DISPLAY)"
echo "--------------------------------------------------"
echo "  Total Warnings: $WARNING_COUNT"
echo "  Total Errors:   $ERROR_COUNT"
echo "=================================================="

if [ $BUILD_STATUS -ne 0 ]; then
    echo "[ERROR] Build failed!"
    pause_if_interactive "Press Enter to exit..."
    exit $BUILD_STATUS
fi

echo "[SUCCESS] Build completed successfully with Clang."
pause_if_interactive "Press Enter to continue..."
