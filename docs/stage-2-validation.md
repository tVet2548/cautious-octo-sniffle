# Stage 2 validation report

Date: 2026-12-08

## Passed checks

- `mod.json` parses and declares GD 2.2091 for `win` and `android`.
- `docs/replay-example.json` validates against the replay-v1 JSON Schema.
- `logo.png` is a 512×512 RGBA PNG.
- Source checks find the PauseLayer hook, touch-aware buttons, SliderNode, TextInput, PlayLayer HUD attachment, and pointer-width memory constants.
- No Win32-only headers or Windows system APIs are used by the Stage 2 UI sources.

Run the repeatable checks with:

```sh
python tools/validate-stage2.py
```

## Not yet verified

- A C++ compile or link was not run because `GEODE_SDK` is not installed or configured in this environment.
- The mod has not been launched in Geometry Dash 2.2091.
- Touch behavior has not been physically tested on Android 64-bit or 32-bit hardware.
- The search and replay file actions are currently queued through `UIState`; Stage 3 will connect those requests to the Cognitive Core and JSON manager.

A passing Python/source validation is not a substitute for the three platform builds.
