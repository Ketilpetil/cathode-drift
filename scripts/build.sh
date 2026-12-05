#!/usr/bin/env bash
# Bygg Cathode Drift (VST3 + AU + Standalone).
# macOS:  ./scripts/build.sh            (krever Xcode Command Line Tools)
# Windows: cmake -B build -G "Visual Studio 17 2022" -A x64 && cmake --build build --config Release
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build}"
CONFIG="${CONFIG:-Release}"

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$CONFIG" -G Ninja
cmake --build "$BUILD_DIR" --config "$CONFIG"

echo
echo "Ferdige binærer ligger i:"
find "$BUILD_DIR" -name "*.vst3" -o -name "*.component" -o -name "Cathode Drift" -type f 2>/dev/null | head -20
