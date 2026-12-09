# ILL Auto-Solver — Cognitive Core Architecture

## Runtime pipeline

1. **Game adapter** — hooks the verified `GJBaseGameLayer::processCommands(float, bool, bool)` binding and runs once at the `isLastTick` boundary. It checks that the active base layer is the current `PlayLayer` before touching level state.
2. **Spatial scanner** — borrows `PlayLayer::m_objects` only during that boundary, filters to a 500-unit forward window, classifies verified 2.2091 `GameObjectType` values, and copies only IDs, kinds, relative X distance, and bounding rectangles into a fixed 256-object snapshot. No `GameObject*` is retained by the core.
3. **Player state snapshot** — copies position, vertical velocity, grounded/dead state, and the mode flags available in the 2.2091 bindings. It is an observation layer, not a replacement for the game's physics engine.
4. **Gamemode policy** — uses grounded/orb gates for discrete jump modes, an approximate UFO apex guard, and altitude-aware priors for Ship/Wave/Swing. These are heuristic pruning signals; moving triggers, gravity changes, speed portals, and collision ordering are not simulated exactly.
5. **Bounded MCTS planner** — uses UCB1 selection, expansion, heuristic evaluation, and backpropagation over upcoming scanned hazards. It has a hard node cap, per-call iteration budget, and a pointer-width-dependent memory ceiling. The search is geometric/heuristic; it does **not** claim to run cloned game-physics rollouts or prove a route is solvable.
6. **Taboo memory** — stores deaths in a fixed-size 24-unit spatial hash grid. A cell becomes taboo after three deaths; stale records expire after 90 seconds of physics-step time. Open addressing is kept below a 75% load factor, and overflow replacement evicts the oldest record.
7. **Practice checkpoint backtracking** — after 60 deaths for P1 in the same spatial cell, a request is queued. It executes only after the player is alive again, only in Practice Mode, and only when `checkpoint-backtracking` is enabled. It uses `PlayLayer::removeCheckpoint(false)` up to twice and always preserves at least one checkpoint.
8. **Input injector** — applies replay and policy transitions through the verified `PlayerObject::pushButton(PlayerButton)` / `releaseButton(PlayerButton)` methods. Discrete modes use a one-shot latch so a cached Press decision cannot become repeated spam. Replay input remains on the game's normal player-button path.
9. **Replay manager** — validates schema, GD version, level ID, physics rate metadata, dual/player values, monotonic steps, file size, and event count before import/export. Filenames are restricted to simple alphanumeric, dash, and underscore names.
10. **TAS pass** — removes only repeated writes that request the already-current button state. It does not reorder transitions or claim physics-equivalence proof.
11. **Diagnostics** — every `ILL_LOG_*` call is gated by the `diagnostic-logging` mod setting and writes through `geode::log` to the regular Geode log file.

## Search and Turbo behavior

The planner is deterministic and heuristic: it branches Press/Release decisions along the hazards visible in the current scan, scores the next hazard, and backpropagates discounted path scores. It does not change game `dt`, fast-forward the game, or execute multiple physics steps from the render thread.

The UI's 1x–20x Turbo control scales the planner's bounded iteration budget and the frequency of replanning. It increases decision work, not the game's actual simulation speed. Android 32-bit remains capped at 24 planner iterations per call and 8,192 nodes.

The physics-step counter increments once for the last command-processing pass. The replay schema currently records a 240 Hz target because GD 2.2091's normal gameplay tick is the intended replay basis; it still needs on-device/in-game timing verification before describing every device/configuration as a measured 240 Hz clock.

## Input and replay behavior

- Smart Solve refuses to inject policy input outside Practice Mode.
- Auto-Play refuses to run while Practice Mode is active.
- When Auto-Play is selected with a replay loaded, the mod calls the verified `PlayLayer::resetLevelFromStart()` method, rewinds the replay cursor to step zero, and then feeds recorded transitions through `PlayerObject` button methods.
- Replays are specific to one level ID and one player topology. A dual replay is rejected if the live level has no player 2.
- Replay data contains discrete press/release edges. It does not serialize level object state, random seeds, trigger state, or a save-state snapshot. Exact replay determinism across altered settings, frame timing, or game builds is not guaranteed.

## Memory ceilings

The compile-time profile uses `sizeof(void*)` to choose budgets:

| Budget | 32-bit | 64-bit |
|---|---:|---:|
| Taboo entries | 2,048 | 16,384 |
| Taboo storage ceiling | 256 KiB | 2 MiB |
| MCTS nodes | 8,192 | 65,536 |
| MCTS arena ceiling | 2 MiB | 16 MiB |
| Replay events | 65,536 | 1,000,000 |
| Replay JSON file | 4 MiB | 48 MiB |
| MCTS iterations/call | 24 | 64 |

The core uses a fixed `std::array` for taboo records and reserves a bounded MCTS node vector. Replay parsing checks file size before allocating the full input vector.

## Lifetime and portability invariants

- `PlayLayer*`, `PlayerObject*`, `GameObject*`, and `CCArray*` are borrowed and used only during the active command boundary; scanner snapshots contain no raw game pointers.
- No guessed offsets, raw address calls, Win32-only APIs, or platform-specific system headers are used in the solver source.
- The Geode manifest declares platform families `win` and `android`; CLI build selection is `geode build`, `geode build -p android64`, and `geode build -p android32`.
- The code must still be compiled and smoke-tested against an installed Geode v6.1.0 SDK and then tested on actual GD 2.2091 Windows/Android targets. Host-only unit tests are not a substitute for those builds.
