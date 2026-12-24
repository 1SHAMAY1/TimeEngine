#!/bin/bash
# BuildDebug.sh (Mac Makefiles)

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"

echo "[=== Building TimeEngine (Mac Debug via make) ===]"
cd "$ROOT_DIR"

MAKEFILE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/gmake2"

if [ ! -f "$MAKEFILE_DIR/Makefile" ]; then
    echo "[ERROR] Makefile not found in $MAKEFILE_DIR. Please run GenerateProjectFiles.sh first."
    [ -t 0 ] && read -p "Press Enter to exit..."
    exit 1
fi

# Run TimeEngine code quality and architecture safety checks once upfront
if command -v premake5 &> /dev/null; then
    echo "[INFO] Running architecture and code safety rule check..."
    premake5 --file="Premake5.lua" check-rules
    if [ $? -ne 0 ]; then
        echo "[ERROR] Rule check failed! Build aborted."
        [ -t 0 ] && read -p "Press Enter to exit..."
        exit 1
    fi
fi

echo "[INFO] Running make..."
make -C "$MAKEFILE_DIR" config=debug -j$(sysctl -n hw.ncpu) CC="${CC:-clang}" CXX="${CXX:-clang++}"
if [ $? -ne 0 ]; then
    echo "[ERROR] Build failed!"
    [ -t 0 ] && read -p "Press Enter to exit..."
    exit 1
fi

echo ""
echo "[SUCCESS] Build completed successfully."
[ -t 0 ] && read -p "Press Enter to continue..."
