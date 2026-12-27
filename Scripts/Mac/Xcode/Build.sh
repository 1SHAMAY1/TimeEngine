#!/bin/bash
# Build.sh (Mac Xcode) - Incremental ThirdParty + Premake + Rule Check + Build + App Packaging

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

XCODE_CONFIG="Debug"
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

echo "[=== Building TimeEngine (Mac Xcode | Config: $XCODE_CONFIG | Graphics: $GRAPHICS_API | UI: $UI_BACKEND) ===]"

# Locate premake5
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

# 1. Incremental ThirdParty check: Customizable_Logger
EXPECTED_CMAKE_STAMP="mac-xcode-$CMAKE_BUILD_TYPE"
LOGGER_BUILD_DIR="$ROOT_DIR/ThirdParty/Customizable_Logger/build"
LOGGER_LIB="$LOGGER_BUILD_DIR/lib/libCustomizable_Logger.a"
LOGGER_STAMP="$LOGGER_BUILD_DIR/.cmake_config.stamp"
SAVED_LOGGER_STAMP=""
[ -f "$LOGGER_STAMP" ] && SAVED_LOGGER_STAMP="$(cat "$LOGGER_STAMP")"
if [ ! -f "$LOGGER_LIB" ] || [ "$SAVED_LOGGER_STAMP" != "$EXPECTED_CMAKE_STAMP" ]; then
    echo "[INFO] Configuring and building Customizable_Logger ($EXPECTED_CMAKE_STAMP)..."
    rm -rf "$LOGGER_BUILD_DIR"
    mkdir -p "$LOGGER_BUILD_DIR"
    (
        cd "$LOGGER_BUILD_DIR" && \
        cmake .. -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON && \
        cmake --build . --config "$CMAKE_BUILD_TYPE"
    )
    if [ $? -ne 0 ]; then
        echo "[ERROR] Logger CMake configure/build failed."
        pause_if_interactive "Press Enter to exit..."
        exit 1
    fi
    printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$LOGGER_STAMP"
else
    echo "[INFO] Logger library found ($EXPECTED_CMAKE_STAMP); skipping CMake build."
fi

# 2. Incremental ThirdParty check: GLFW
GLFW_BUILD_DIR="$ROOT_DIR/ThirdParty/GLFW/build"
GLFW_LIB="$GLFW_BUILD_DIR/src/libglfw3.a"
GLFW_STAMP="$GLFW_BUILD_DIR/.cmake_config.stamp"
SAVED_GLFW_STAMP=""
[ -f "$GLFW_STAMP" ] && SAVED_GLFW_STAMP="$(cat "$GLFW_STAMP")"
if [ ! -f "$GLFW_LIB" ] || [ "$SAVED_GLFW_STAMP" != "$EXPECTED_CMAKE_STAMP" ]; then
    echo "[INFO] Configuring and building GLFW ($EXPECTED_CMAKE_STAMP)..."
    rm -rf "$GLFW_BUILD_DIR"
    mkdir -p "$GLFW_BUILD_DIR"
    (
        cd "$GLFW_BUILD_DIR" && \
        cmake ../glfw -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE="$CMAKE_BUILD_TYPE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON && \
        cmake --build . --config "$CMAKE_BUILD_TYPE"
    )
    if [ $? -ne 0 ]; then
        echo "[ERROR] GLFW CMake configure/build failed."
        pause_if_interactive "Press Enter to exit..."
        exit 1
    fi
    printf '%s\n' "$EXPECTED_CMAKE_STAMP" > "$GLFW_STAMP"
else
    echo "[INFO] GLFW library found ($EXPECTED_CMAKE_STAMP); skipping CMake build."
fi

# 3. Incremental Premake Regeneration Check
XCODE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/xcode4"
STAMP_FILE="$XCODE_DIR/.premake_args.stamp"
CURRENT_STAMP="graphics-api=$GRAPHICS_API|ui-backend=$UI_BACKEND"

WORKSPACE_FILE=""
if [ -d "$XCODE_DIR" ]; then
    WORKSPACE_FILE="$(find "$XCODE_DIR" -maxdepth 1 -name "*.xcworkspace" | head -n 1)"
fi

NEED_PREMAKE=0
PREMAKE_REASON=""

if [ -z "$WORKSPACE_FILE" ]; then
    NEED_PREMAKE=1
    PREMAKE_REASON="Generated .xcworkspace is missing"
elif [ ! -f "$STAMP_FILE" ] || [ "$(cat "$STAMP_FILE" 2>/dev/null)" != "$CURRENT_STAMP" ]; then
    NEED_PREMAKE=1
    PREMAKE_REASON="Premake arguments changed or stamp missing"
elif ! command -v git >/dev/null 2>&1 || ! git -C "$ROOT_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    NEED_PREMAKE=1
    PREMAKE_REASON="git unavailable; regenerating project files safely"
else
    while IFS= read -r status_line; do
        [ -z "$status_line" ] && continue
        xy="${status_line:0:2}"
        filepath="${status_line:3}"
        filepath="${filepath//\"/}"

        case "$filepath" in
            Premake5.lua|*/Premake5.lua|Scripts/Premake/*)
                NEED_PREMAKE=1
                PREMAKE_REASON="Premake configuration changed ($filepath)"
                break
                ;;
        esac

        case "$xy" in
            *A*|*D*|*R*|"??")
                if printf '%s\n' "$filepath" | grep -Eiq '\.(cpp|hpp|h|c|inl|mm|m)($| -> )'; then
                    NEED_PREMAKE=1
                    PREMAKE_REASON="Source file list changed ($xy $filepath)"
                    break
                fi
                ;;
        esac
    done <<EOF
$(git -C "$ROOT_DIR" -c core.quotepath=false status --porcelain -uall)
EOF
fi

cd "$ROOT_DIR"

if [ "$NEED_PREMAKE" -eq 1 ]; then
    echo "[INFO] Running Premake ($PREMAKE_REASON)..."
    "$PREMAKE_BIN" --graphics-api="$GRAPHICS_API" --ui-backend="$UI_BACKEND" xcode4 --file="$ROOT_DIR/Premake5.lua"
    if [ $? -ne 0 ]; then
        echo "[ERROR] Premake generation failed."
        pause_if_interactive "Press Enter to exit..."
        exit 1
    fi
    mkdir -p "$XCODE_DIR"
    printf '%s\n' "$CURRENT_STAMP" > "$STAMP_FILE"
    WORKSPACE_FILE="$(find "$XCODE_DIR" -maxdepth 1 -name "*.xcworkspace" | head -n 1)"
else
    echo "[INFO] Project files are up to date; skipping Premake regeneration."
fi

if [ -z "$WORKSPACE_FILE" ]; then
    echo "[ERROR] Xcode Workspace not found in $XCODE_DIR after Premake."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 4. Incremental Rule Check (changed files only)
echo "[INFO] Running incremental architecture and code safety rule check (--changed-only)..."
"$PREMAKE_BIN" --file="$ROOT_DIR/Premake5.lua" --changed-only check-rules
if [ $? -ne 0 ]; then
    echo "[ERROR] Rule check failed! Build aborted."
    pause_if_interactive "Press Enter to exit..."
    exit 1
fi

# 5. Incremental Build
echo "[INFO] Running xcodebuild ($XCODE_CONFIG)..."
DEVELOPER_DIR="/Applications/Xcode.app/Contents/Developer" xcodebuild -workspace "$WORKSPACE_FILE" -scheme TimeEditor -configuration "$XCODE_CONFIG" -parallelizeTargets build
if [ $? -ne 0 ]; then
    echo "[ERROR] Build failed!"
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
echo "[SUCCESS] Build completed successfully."
pause_if_interactive "Press Enter to continue..."
