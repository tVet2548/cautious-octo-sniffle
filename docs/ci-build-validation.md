# CI build hardening — local validation report

## Changes

- Corrected `mod.json` `geode` from `v6.1.0` to `6.1.0`. Geode SDK 6.1.0 CMake strips the patch portion but does not strip a leading `v`, so the previous value normalized to `v6.1` while the installed SDK normalized to `6.1`; this rejected all three platforms before compilation. Stage 2, Stage 3 and CI validators now lock in the numeric form.

- Added a deterministic logo-generation step before validation and in each independent platform build checkout. The Stage 2 validator now reports the actual PNG size/mode and the exact regeneration command when the asset is invalid.

- Added `.github/workflows/build.yml` with validation, Windows x64, Android ARMv7 (32-bit), Android ARM64 (64-bit), package merge, checksum and artifact-upload jobs.
- Pinned the Geode build action, Geode 2.2091 bindings, checkout, setup-python and upload-artifact action revisions; pinned Geode CLI `v4.0.2` and Android NDK `29.0.14206865`.
- Added `.geode` archive verification for root `mod.json`, `about.md`, `logo.png`, and native PE/ELF architecture headers.
- Fixed TabooMemory expiration so a removed open-addressing entry becomes a tombstone rather than prematurely terminating a lookup chain.
- Replaced `std::vector::reserve` in MCTS with an exact fixed-size `new (std::nothrow) Node[]` backing allocation, preserving the platform arena ceiling.
- Ensured replay playback releases all synthetic buttons after its final input transition.

## Local test results

| Check | Result |
|---|---|
| Workflow YAML parse and workflow invariant validator | PASS |
| Stage 2 manifest / UI / logo / replay schema validator | PASS (canonical logo regenerated before validation) |
| Stage 3 core / binding / logging / budget source validator | PASS |
| Strict C++23 core smoke tests (`-Wall -Wextra -Wpedantic -Werror`) | PASS |
| Cognitive core AddressSanitizer + UndefinedBehaviorSanitizer | PASS |
| Synthetic `.geode` verifier fixtures: Win64 / Android32 / Android64 / Combined | PASS |
| Negative ABI fixture (ELF64 placed in Android32 package) rejected | PASS |
| Synthetic universal merge / SHA-256 / release ZIP integration fixture | PASS |
| JSON parsing and Python bytecode compilation | PASS |

## Build limitation

A full Geode mod build was **not run locally**. CMake stops at the project's explicit SDK guard because `GEODE_SDK` is unset; the Geode CLI and Android NDK are also unavailable in this environment. Therefore no actual `.geode` package or target binary is claimed as locally built. The GitHub Actions matrix is configured to perform those builds and fail if a platform binary or a correct native architecture is missing.

`actionlint` could not be run because the Go module proxy was unreachable from this environment. Workflow syntax was checked with PyYAML and the project-specific CI validator instead.
