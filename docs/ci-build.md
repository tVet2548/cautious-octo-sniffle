# GitHub Actions build and release pipeline

## Targets

The workflow at `.github/workflows/build.yml` builds the same source against three Geode targets:

| Job target | Runner | Native ABI |
|---|---|---|
| `Win64` | `windows-latest` | Windows x86-64 PE DLL |
| `Android32` | `ubuntu-latest` | Android ARMv7 / `armeabi-v7a` ELF32 |
| `Android64` | `ubuntu-latest` | Android ARM64 / `arm64-v8a` ELF64 |

The manifest continues to declare platform families `win` and `android`; Android ABI selection is made with the Geode build target, not by adding `android32` or `android64` keys to `mod.json`.

## Pipeline gates

1. **Validate** — installs pinned Python tooling, regenerates the canonical 512×512 RGBA logo from `tools/generate_logo.py`, checks the mod manifest and replay schema, parses the workflow, runs the strict C++ cognitive-core tests, then repeats the core tests with AddressSanitizer and UndefinedBehaviorSanitizer.
2. **Build** — regenerates the same canonical logo in each clean runner checkout, then uses the official Geode build action, Geode SDK version `given` from `mod.json` (`geode: "6.1.0"`, without a leading `v` to satisfy the SDK CMake version comparison), the pinned GD 2.2091 bindings revision, CLI `v4.0.2`, and Android NDK `29.0.14206865`. Every target uploads its `.geode` package as a separate artifact.
3. **Verify each package** — checks the `.geode` ZIP container and root metadata, then reads the native binary header and rejects an incorrect architecture (PE AMD64, ELF32 ARM, ELF64 AArch64).
4. **Merge** — combines the three platform packages into one universal `.geode` file. Zstandard compression is deliberately disabled for this merge so the CI verifier can inspect native headers with Python's standard-library ZIP reader.
5. **Release bundle** — creates a ZIP containing the universal `.geode`, `BUILD-INFO.txt` and `SHA256SUMS`, then uploads the files as a 30-day Actions artifact.

Build action, bindings commit, checkout, setup-python and upload-artifact action references are pinned to immutable commit IDs. The Geode CLI is pinned to the latest verified stable tag at workflow authoring time (`v4.0.2`).

## Run it

Push the project to GitHub, open **Actions → Geode CI Build**, and run it with **Run workflow**, or let it run on a push / pull request. The pipeline fails closed: missing `.geode` output, missing platform binaries, invalid package ZIP, or a mismatched PE/ELF architecture fails the respective job and prevents the universal package job from running.

Expected final artifact name:

```text
ILL-Auto-Solver-v0.3.0-universal
```

It contains the universal `.geode`, the release ZIP, `SHA256SUMS`, and `BUILD-INFO.txt`.

## Local checks vs. real target builds

The local validation run checks workflow YAML, manifest/schema constraints, the cognitive core with strict compiler warnings, the same core under ASan/UBSan, and the package verifier against synthetic PE/ELF fixtures. These checks do **not** produce a real Geode binary.

A real target build requires the Geode SDK, Geode CLI, and Android NDK. Those are not installed in the editing environment. The GitHub Actions matrix is the authoritative build step; the generated platform packages must pass the binary-header checks before a merged `.geode` is uploaded.
