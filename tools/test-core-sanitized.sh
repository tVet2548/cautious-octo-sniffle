#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/ill-auto-solver-core-sanitized"
CXX="${CXX:-clang++}"
"$CXX" -std=c++23 -O1 -g -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Wall -Wextra -Wpedantic -Werror \
  -I"$ROOT/include" -I"$ROOT/src" \
  "$ROOT/tests/core_smoke.cpp" \
  "$ROOT/src/brain/GamemodePolicy.cpp" \
  "$ROOT/src/brain/MctsPlanner.cpp" \
  "$ROOT/src/brain/TabooMemory.cpp" \
  "$ROOT/src/brain/TASOptimizer.cpp" \
  -o "$OUT"
ASAN_OPTIONS="detect_leaks=1:halt_on_error=1" UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1" "$OUT"
printf 'Cognitive core ASan/UBSan tests: PASS\\n'
