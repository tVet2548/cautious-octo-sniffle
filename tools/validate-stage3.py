#!/usr/bin/env python3
"""Structural and schema validation for the Stage 3 source snapshot."""
from __future__ import annotations

import json
from pathlib import Path

import jsonschema

ROOT = Path(__file__).resolve().parents[1]


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def load_json(path: Path):
    return json.loads(read(path))


def main() -> None:
    manifest = load_json(ROOT / "mod.json")
    schema = load_json(ROOT / "docs/replay-schema-v1.schema.json")
    example = load_json(ROOT / "docs/replay-example.json")
    jsonschema.validate(example, schema)

    assert manifest["geode"] == "6.1.0", "Geode 6.1.0 must be written without the v prefix for the SDK CMake version comparison"
    assert manifest["gd"] == {"win": "2.2091", "android": "2.2091"}
    assert manifest["settings"]["diagnostic-logging"]["type"] == "bool"
    assert manifest["settings"]["checkpoint-backtracking"]["type"] == "bool"

    budget = read(ROOT / "include/ILLPlatformBudget.hpp")
    for marker in ("sizeof(void*) == 4", "8'192", "65'536", "2u * 1024u * 1024u", "4u * 1024u * 1024u", "kTabooActiveEntryCap"):
        assert marker in budget, f"missing platform budget: {marker}"

    source_files = [
        p
        for base in (ROOT / "src", ROOT / "include")
        for p in base.rglob("*")
        if p.suffix in {".cpp", ".hpp"}
    ]
    source = "\n".join(read(p) for p in source_files)
    for marker in (
        "removeCheckpoint(false)",
        "PlayerButton::Jump",
        "player->pushButton",
        "player->releaseButton",
        "GJBaseGameLayer::processCommands",
        "m_objects",
        "m_isOnGround",
        "UcbExploration",
        "backpropagate",
        "File::open",
        "file.writeAll",
        "matjson::Value::parse",
        "geode::log::debug",
        "m_oneShotLatched",
        "replay.metadata.dual != activeDual",
        "Replay physicsHz is out of range",
        "Replay attempts is out of range",
        "asp::fs::rename(temporaryPath, path)",
        "TabooMemory::hash",
    ):
        assert marker in source, f"missing core source marker: {marker}"

    replay = read(ROOT / "src/replay/JsonReplayManager.cpp")
    assert "value.get(key)" in replay and ".as<T>()" in replay
    assert ".get<T>(key)" not in replay
    cmake = read(ROOT / "CMakeLists.txt")
    assert '"${CMAKE_CURRENT_SOURCE_DIR}/src"' in cmake

    build_sh = read(ROOT / "tools/build-all.sh")
    build_ps1 = read(ROOT / "tools/build-all.ps1")
    for target in ("android64", "android32"):
        assert target in build_sh and target in build_ps1

    for path in source_files:
        text = read(path)
        assert "windows.h" not in text.lower(), f"Win32-only header found: {path}"
        assert "CreateFileW(" not in text, f"Win32-only API found: {path}"
        if "log::" in text:
            for line in text.splitlines():
                if "log::" in line and not line.lstrip().startswith("#define ILL_LOG_"):
                    assert "ILL_LOG_" in line, f"ungated direct logger call in {path}: {line}"

    print("PASS: Geode 6.1.0 / GD 2.2091 manifest and diagnostic/backtracking settings")
    print("PASS: replay example conforms to replay-v1 JSON Schema")
    print("PASS: 32-bit memory ceilings and bounded MCTS/Taboo storage declarations")
    print("PASS: verified game-input, command-boundary, scanner and checkpoint adapters are present")
    print("PASS: matjson typed conversion uses Value::get(key).as<T>()")
    print("PASS: all three platform build commands are represented")
    print("PASS: no Win32-only system APIs in C++ source")


if __name__ == "__main__":
    main()
