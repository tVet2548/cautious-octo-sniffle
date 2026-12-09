#!/usr/bin/env python3
"""Repeatable structural checks for the Stage 2 project snapshot."""
from __future__ import annotations

import json
from pathlib import Path
from PIL import Image
import jsonschema

ROOT = Path(__file__).resolve().parents[1]


def read_json(path: Path):
    with path.open("r", encoding="utf-8") as stream:
        return json.load(stream)


def main() -> None:
    manifest = read_json(ROOT / "mod.json")
    schema = read_json(ROOT / "docs" / "replay-schema-v1.schema.json")
    replay = read_json(ROOT / "docs" / "replay-example.json")
    jsonschema.validate(instance=replay, schema=schema)

    assert manifest["geode"] == "6.1.0", "Geode 6.1.0 must be written without the v prefix for the SDK CMake version comparison"
    assert manifest["gd"] == {"win": "2.2091", "android": "2.2091"}
    assert manifest["id"] == "sheldon.ill-auto-solver"

    logo_path = ROOT / "logo.png"
    with Image.open(logo_path) as logo:
        assert logo.format == "PNG", (
            f"logo.png must be PNG; found {logo.format!r}. "
            "Regenerate it with: python3 tools/generate_logo.py"
        )
        assert logo.size == (512, 512), (
            f"logo.png must be 512x512; found {logo.size[0]}x{logo.size[1]}. "
            "Regenerate it with: python3 tools/generate_logo.py"
        )
        assert logo.mode == "RGBA", (
            f"logo.png must use RGBA; found mode {logo.mode!r}. "
            "Regenerate it with: python3 tools/generate_logo.py"
        )

    budget = (ROOT / "include" / "ILLPlatformBudget.hpp").read_text(encoding="utf-8")
    assert "sizeof(void*) == 4" in budget
    assert "8'192" in budget and "2u * 1024u * 1024u" in budget
    assert "65'536" in budget

    ui_sources = "\n".join(
        path.read_text(encoding="utf-8")
        for path in (ROOT / "src" / "ui").glob("*.cpp")
    )
    for required in (
        "PauseLayer::customSetup",
        "SliderNode::create",
        "TextInput::create",
        "setTouchMultiplier",
        "onEnterTransitionDidFinish",
        "CognitiveHUD",
    ):
        assert required in ui_sources, f"missing UI feature marker: {required}"

    assert "windows.h" not in ui_sources
    print("PASS: mod manifest and platform family declarations")
    print("PASS: replay example validates against replay-v1 JSON schema")
    print("PASS: logo.png is 512x512 RGBA PNG")
    print("PASS: 32-bit memory budget declarations")
    print("PASS: PauseLayer, touch UI, slider, TextInput and HUD source checks")


if __name__ == "__main__":
    main()
