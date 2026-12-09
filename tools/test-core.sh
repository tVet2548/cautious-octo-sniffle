#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/ill-auto-solver-core-smoke"
clang++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I"$ROOT/include" -I"$ROOT/src" \
  "$ROOT/tests/core_smoke.cpp" \
  "$ROOT/src/brain/GamemodePolicy.cpp" \
  "$ROOT/src/brain/MctsPlanner.cpp" \
  "$ROOT/src/brain/TabooMemory.cpp" \
  "$ROOT/src/brain/TASOptimizer.cpp" \
  -o "$OUT"
"$OUT"
printf 'Cognitive core smoke tests: PASS\\n'
