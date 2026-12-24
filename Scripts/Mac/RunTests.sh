#!/usr/bin/env bash
# ==============================================================================
# TimeEngine Headless Test Runner (macOS)
# Runs tests against the current built binary without compiling.
# ==============================================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$SCRIPT_DIR/../.."

TARGET_EXE=$(find "$ROOT_DIR/Artifacts/Bin" -path "*/Debug-macosx*" -name "TimeEditor" -type f 2>/dev/null | head -n 1)
if [ -z "$TARGET_EXE" ]; then
    TARGET_EXE=$(find "$ROOT_DIR/Artifacts/Bin" -path "*/Release-macosx*" -name "TimeEditor" -type f 2>/dev/null | head -n 1)
fi

if [ -z "$TARGET_EXE" ]; then
    echo "[ERROR] TimeEngine executable not found in Artifacts/Bin/Debug-macosx* or Artifacts/Bin/Release-macosx*."
    echo "Please build the project first using Scripts/Mac/BuildDebug.sh"
    exit 1
fi

ENGINE_DIR=$(find "$ROOT_DIR/Artifacts/Bin" -path "*/Debug-macosx*/Engine" -type d 2>/dev/null | head -n 1)
if [ -z "$ENGINE_DIR" ]; then
    ENGINE_DIR=$(find "$ROOT_DIR/Artifacts/Bin" -path "*/Release-macosx*/Engine" -type d 2>/dev/null | head -n 1)
fi
if [ -n "$ENGINE_DIR" ]; then
    BIN_CONFIG_DIR=$(dirname "$ENGINE_DIR")
    DYLD_PATHS=$(find "$BIN_CONFIG_DIR" -maxdepth 1 -type d | tr '\n' ':')
    export DYLD_LIBRARY_PATH="${DYLD_PATHS}${DYLD_LIBRARY_PATH:-}"
fi

echo "[TimeEngine] Executing headless tests with: $TARGET_EXE"
"$TARGET_EXE" --headless --test "$@"
exit $?
