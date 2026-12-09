# ILL Auto-Solver (Cognitive Edition)

An experimental Geometry Dash Geode mod focused on bounded spatial heuristics, Practice Mode experimentation, and input replay through normal game button methods.

## Targets

- Geometry Dash: **2.2091**
- Geode SDK / loader: **6.1.0**
- Windows: **win / Win64**
- Android: **android64** and **android32** (separate ABI builds)

The `mod.json` manifest declares platform families `win` and `android`. The Android ABIs are selected independently by the Geode CLI (`geode build -p android32` / `android64`).

## Design principles

- Read the live game world only at a verified command-processing boundary.
- Copy object geometry into bounded snapshots; do not retain game object pointers in the planner.
- Keep TabooMemory and MCTS under compile-time pointer-width memory ceilings.
- Restrict cognitive search and checkpoint backtracking to Practice Mode.
- Keep Normal Mode opt-in and replay-only; imported replay playback starts by resetting the level through the game's `resetLevelFromStart()` method.
- Validate all imported JSON and file names before allocating or touching the filesystem.
- Keep diagnostic logging optional through Geode Settings.

## Current status

Stage 1 establishes the SDK/bindings contract. Stage 2 implements the touch-first SolverPopup, PauseLayer entry point, keyboard shortcuts, HUD and 512×512 logo. Stage 3 (source version 0.3.0) adds the spatial scanner, gamemode policy, bounded UCB1/MCTS planner, hashed death heatmap, Practice checkpoint backtracking, replay JSON manager with atomic file replacement, button injector, conservative TAS cleanup, and optional `geode::log` diagnostics.

The pure C++ cognitive-core smoke tests, ASan/UBSan run, package-verifier fixtures, and Python structural/schema checks pass. `.github/workflows/build.yml` provides a three-target GitHub Actions build (Win64, Android32, Android64), verifies PE/ELF architecture headers in each `.geode`, merges a universal package, and uploads a checksummed release bundle. A full mod build has not yet been run in the current local environment because it has no configured Geode SDK, Geode CLI, or Android NDK; real target binaries and device runtime behavior remain unverified until the workflow runs on GitHub.

## Credits

- RobTop Games — Geometry Dash.
- Geode SDK contributors — mod loader, SDK, UI primitives, and bindings.
