# Stage 3 — Cognitive Core Validation

Date: 2026-12-08

## Implemented

- `SpatialScanner`: 500-unit lookahead, bounded 256-object snapshot, verified 2.2091 object type classification, P1/P2 player snapshots.
- `GamemodePolicy`: grounded/orb gating, approximate UFO apex guard, altitude-aware continuous-mode priors, taboo-strategy alternation.
- `TabooMemory`: fixed-capacity 24-unit open-addressed grid, 75% active load cap, 3-death taboo threshold, 90-second expiry, bounded oldest-entry replacement.
- `MctsPlanner`: UCB1 selection/expansion/backpropagation, hazard progression, pointer-width memory cap and iteration cap.
- `CheckpointBacktracker`: delayed Practice Mode backtrack after 60 P1 deaths in the same cell; removes up to two recent checkpoints and preserves one. Can be disabled in Geode Settings.
- `JsonReplayManager`: matjson parse/serialize, integer range and schema/version/level/input checks, filename normalization, bounded `asp::fs` IO, temporary-file + rename export, platform file/input caps.
- `InputInjector`: verified `PlayerObject::pushButton` / `releaseButton` calls, one-shot press latch, replay scheduler, P1/P2 and bounded recording.
- `TASOptimizer`: removes only duplicate state writes; preserves press/release order.
- `geode::log` diagnostics gated by `diagnostic-logging` setting. Replay load/export, parser errors, taboo deaths, checkpoint backtracking, planner fallback, and runtime attach/detach emit diagnostics.

## Checks run

- `bash tools/test-core.sh` — PASS (clang++ C++23 with `-Wall -Wextra -Wpedantic -Werror`).
- Core smoke executable rebuilt and run with AddressSanitizer + UndefinedBehaviorSanitizer — PASS.
- `python3 tools/validate-stage2.py` — PASS (manifest, JSON example, logo dimensions, touch UI and platform budgets).
- `python3 tools/validate-stage3.py` — PASS (replay schema, pointer-width caps, bindings markers, filesystem/logging and platform script checks).
- `mod.json`, replay schema and replay example parsed with Python's JSON parser — PASS.
- CMake configure was attempted with GNU 14.2.0 and stopped at the explicit `GEODE_SDK is not set` guard.
- `clang++ -m32` probe was attempted; the host lacks 32-bit C++ standard-library headers (`<array>` not found).

## Not verified in this environment

- Full Geode mod compilation/link: BLOCKED because `GEODE_SDK` is not installed/configured.
- Android 32-bit cross-compilation: BLOCKED because this host lacks the 32-bit C++ standard-library headers/toolchain and Android NDK sysroot.
- Windows, Android64, Android32 runtime behavior and touch latency: NOT RUN.
- Real-level route success, replay determinism, and measured 240 Hz step timing: NOT PROVEN. The current MCTS is a bounded geometric heuristic, not a second instance of the game's full physics engine.

Do not describe this snapshot as a successfully built `.geode` binary until all three native targets are compiled and exercised in-game.
