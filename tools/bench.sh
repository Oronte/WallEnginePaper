#!/usr/bin/env bash
# Measures the CPU cost of WallEnginePaper on a few typical wallpapers ("Steady state" line of the log).
# Usage: tools/bench.sh [seconds] [wallpaper...]   (from the repository root, running instance closed first)
set -u
EXE="build/vs2026/Release/WallEnginePaper.exe"
LOG="$APPDATA/WallEnginePaper/log.txt"
SECS="${1:-30}"; shift || true
TARGETS=("$@")
if [ ${#TARGETS[@]} -eq 0 ]; then
  TARGETS=("assets/shaders/aurora.hlsl" "res/logo.png")
fi
"$EXE" --quit >/dev/null 2>&1; sleep 2
for t in "${TARGETS[@]}"; do
  "$EXE" --minimized --no-autopause --gpu-timing --exit-after "$SECS" --wallpaper "$t"
  line=$(grep "Steady state" "$LOG" | tail -1 | sed "s/.*Steady state: //")
  echo "$(basename "$t") | $line"
done
