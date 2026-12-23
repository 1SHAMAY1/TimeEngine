#!/bin/bash
# BuildDebug.sh (Linux Clang)

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
ROOT_DIR="$( cd "$SCRIPT_DIR/../../.." && pwd )"

echo "[=== Building TimeEngine (Linux Clang Debug) ===]"
MAKEFILE_DIR="$ROOT_DIR/Artifacts/Intermediate/ProjectFiles/gmake2"
cd "$MAKEFILE_DIR" || exit 1

if [ ! -f "Makefile" ]; then
    echo "[ERROR] Makefile not found in $MAKEFILE_DIR. Please run GenerateProjectFiles.sh first."
    [ -t 0 ] && read -p "Press Enter to exit..."
    exit 1
fi

if command -v premake5 &> /dev/null; then
    echo "[INFO] Running architecture and code safety rule check..."
    premake5 --file="$ROOT_DIR/Premake5.lua" check-rules
    if [ $? -ne 0 ]; then
        echo "[ERROR] Rule check failed! Build aborted."
        [ -t 0 ] && read -p "Press Enter to exit..."
        exit 1
    fi
fi

echo "[INFO] Running make with Clang..."
BUILD_LOG=$(mktemp)
make config=debug -j$(nproc 2>/dev/null || echo 2) CC="${CC:-clang}" CXX="${CXX:-clang++}" 2>&1 | tee "$BUILD_LOG"
BUILD_STATUS=${PIPESTATUS[0]}

WARNING_COUNT=$(grep -c -i "warning:" "$BUILD_LOG" 2>/dev/null)
WARNING_COUNT=${WARNING_COUNT:-0}
ERROR_COUNT=$(grep -c -i "error:" "$BUILD_LOG" 2>/dev/null)
ERROR_COUNT=${ERROR_COUNT:-0}
rm -f "$BUILD_LOG"

echo ""
echo "=================================================="
echo "  Build Summary: Clang (Debug)"
echo "--------------------------------------------------"
echo "  Total Warnings: $WARNING_COUNT"
echo "  Total Errors:   $ERROR_COUNT"
echo "=================================================="

if [ $BUILD_STATUS -ne 0 ]; then
    echo "[ERROR] Build failed!"
    [ -t 0 ] && read -p "Press Enter to exit..."
    exit $BUILD_STATUS
fi

echo "[SUCCESS] Build completed successfully with Clang."
[ -t 0 ] && read -p "Press Enter to continue..."
