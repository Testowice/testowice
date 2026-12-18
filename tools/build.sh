#!/bin/sh
# Builds the editor module (WorldEditor Win64 Development). Prints only errors and the result.
#   sh tools/build.sh
cd "$(dirname "$0")/.." || exit 1
OUT=$("/c/Program Files/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" WorldEditor Win64 Development -Project="$(cygpath -w "$PWD")\\World.uproject" -WaitMutex 2>&1)
echo "$OUT" | grep -E "error|warning C|Result:" | head -30
echo "$OUT" | grep -q "Result: Succeeded"
