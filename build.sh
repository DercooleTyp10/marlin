#!/bin/sh
# Builds Marlin.asi (Windows x64) on Linux, macOS or Windows (Git Bash).
# Needs: pip install ziglang==0.17.1, and VH pointing at ViceHook's source (v0.28.1). Default: ./vicehook.
set -e
cd "$(dirname "$0")"
VH=${VH:-vicehook}
[ -f "$VH/sdk/inc/natives.h" ] || { echo "ViceHook's source is not at '$VH'. See README.md, Build."; exit 1; }
${PYTHON:-python3} -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -shared -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  -Wall -Wno-unused-function -Wno-unused-const-variable -Wno-ignored-attributes \
  $EXTRA -I"$VH/sdk/inc" -I"$VH/menu" src/marlin.cpp "$VH/template/SDK/lib/ViceHook.lib" -luser32 -lgdi32 -lgdiplus -lole32 -o "${OUT:-Marlin.asi}"
echo "Built ${OUT:-Marlin.asi}"
