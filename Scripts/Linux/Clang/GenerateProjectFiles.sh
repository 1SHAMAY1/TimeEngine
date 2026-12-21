#!/bin/bash
# GenerateProjectFiles.sh (Linux Clang)

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"

echo "[=== Generating TimeEngine Workspace: Clean + CMake + Premake (Clang) ===]"

# Inline Clean
echo "[🧹 Cleaning previous build artifacts, CMake, and project files...]"
rm -rf "$ROOT_DIR/Artifacts/Bin"
rm -rf "$ROOT_DIR/Artifacts/Bin-Intermediate"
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

# Logger
echo "[≡ CMake configure/build: Logger (Clang)]"
mkdir -p "$ROOT_DIR/ThirdParty/Customizable_Logger/build"
cd "$ROOT_DIR/ThirdParty/Customizable_Logger/build"
cmake .. -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
if [ $? -ne 0 ]; then
    echo "[✖ Logger CMake configuration failed.]"
    read -p "Press Enter to exit..."
    exit 1
fi
cmake --build . --config Debug
if [ $? -ne 0 ]; then
    echo "[✖ Logger build failed.]"
    read -p "Press Enter to exit..."
    exit 1
fi

# GLFW
echo "[≡ CMake configure/build: GLFW (Clang)]"
mkdir -p "$ROOT_DIR/ThirdParty/GLFW/build"
cd "$ROOT_DIR/ThirdParty/GLFW/build"
cmake ../glfw -DGLFW_BUILD_WAYLAND=OFF -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
if [ $? -ne 0 ]; then
    echo "[✖ GLFW CMake configuration failed.]"
    read -p "Press Enter to exit..."
    exit 1
fi
cmake --build . --config Debug
if [ $? -ne 0 ]; then
    echo "[✖ GLFW build failed.]"
    read -p "Press Enter to exit..."
    exit 1
fi

# Premake
GRAPHICS_API="all"
UI_BACKEND="all"
for arg in "$@"; do
    case "$arg" in
        dx11|opengl|vulkan|opengles|metal|all)
            GRAPHICS_API="$arg"
            ;;
        --graphics-api=*)
            GRAPHICS_API="${arg#*=}"
            ;;
        imgui|forgeui)
            UI_BACKEND="$arg"
            ;;
        --ui-backend=*)
            UI_BACKEND="${arg#*=}"
            ;;
    esac
done

echo "[≡ Generating Makefiles with Premake (Graphics API: $GRAPHICS_API, UI Backend: $UI_BACKEND)...]"
cd "$ROOT_DIR"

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

if [ -n "$PREMAKE_BIN" ]; then
    "$PREMAKE_BIN" --graphics-api="$GRAPHICS_API" --ui-backend="$UI_BACKEND" gmake2 --file=Premake5.lua
else
    echo "[!] premake5 not found in ThirdParty/Premake/Linux/ or system PATH."
    echo "    Please install premake5 on your system or place it in ThirdParty/Premake/Linux/premake5."
    read -p "Press Enter to exit..."
    exit 1
fi

if [ $? -ne 0 ]; then
    echo "[✖ Premake generation failed.]"
    read -p "Press Enter to exit..."
    exit 1
fi

echo "[✅ Setup complete. Run Clang/BuildDebug.sh or 'make CC=clang CXX=clang++' to compile.]"
read -p "Press Enter to continue..."
