# Multi-platform build targets

Geode 6.1.0's `mod.json` uses `win` and `android` as platform keys. Its `geode` field is written as `6.1.0` (without a leading `v`): the SDK's `GeodeFile.cmake` version comparison leaves a leading `v` in place and then rejects it against the SDK's numeric `6.1.0`. Android ABI selection happens at build time; `android32` and `android64` are CLI targets, not separate `gd` keys.

The manifest therefore declares:

```json
"gd": {
  "win": "2.2091",
  "android": "2.2091"
}
```

Build independently on a Windows development host:

```powershell
# Windows 64-bit
geode build

# Android ARM64
geode build -p android64

# Android ARM32
geode build -p android32
```

`tools/build-all.ps1` and `tools/build-all.sh` run those three commands in order and stop at the first failed target.

Android builds require Android NDK and the matching Geode binaries:

```sh
geode sdk install-binaries -p android64
geode sdk install-binaries -p android32
```

`ILLPlatformBudget.hpp` derives conservative caps from pointer width. On 32-bit builds, TabooMemory is capped at 256 KiB, MCTS at 8,192 nodes / 2 MiB, replay input at 65,536 events, and replay JSON at 4 MiB. These are hard allocation limits, not tuning suggestions.


## GitHub Actions

`.github/workflows/build.yml` builds `Win64`, `Android32`, and `Android64` on their matching hosted runners. It uses pinned Geode build tooling and bindings, runs core tests plus ASan/UBSan, verifies that every `.geode` contains the expected PE/ELF architecture, merges a universal package, and uploads a checksummed release bundle. See [ci-build.md](ci-build.md) for the pipeline details and its local validation boundary.
