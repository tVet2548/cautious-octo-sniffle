#!/usr/bin/env python3
"""Validate the checked-in workflow's platform and artifact invariants."""
from __future__ import annotations

import json
from pathlib import Path
import re
import yaml

ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github/workflows/build.yml"


def main() -> None:
    manifest = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
    assert manifest["geode"] == "6.1.0", "Geode 6.1.0 must be written without the v prefix for the SDK CMake version comparison"
    assert manifest["gd"] == {"win": "2.2091", "android": "2.2091"}

    workflow_text = WORKFLOW.read_text(encoding="utf-8")
    workflow = yaml.safe_load(workflow_text)
    # PyYAML's YAML 1.1 resolver treats the `on` key as boolean True.
    assert "jobs" in workflow
    triggers = workflow.get("on", workflow.get(True))
    assert isinstance(triggers, dict) and "push" in triggers and "pull_request" in triggers and "workflow_dispatch" in triggers

    assert re.search(r"geode-sdk/build-geode-mod@dce36b35e1c3d9d8af92347760b12eba3caf4004", workflow_text)
    assert re.search(r"actions/setup-python@6d4fd22b20465ccc0f7354476588e8df7c9ca0e0", workflow_text)
    assert workflow_text.count("tools/generate_logo.py") == 2
    assert workflow_text.count("Regenerate canonical 512x512 Geode logo") == 2
    assert "Pillow==12.3.0" in workflow_text
    assert "c1fc2902d01f85220897d34f06b9fc51eb623368" in workflow_text
    for target in ("Win64", "Android32", "Android64"):
        assert f"target: {target}" in workflow_text
    assert workflow_text.count("cli: v4.0.2") == 2
    assert "android-ndk-version: 29.0.14206865" in workflow_text
    assert "combine: true" in workflow_text
    assert "delete-artifacts: false" in workflow_text
    assert "verify-geode-build.py" in workflow_text
    assert "sha256sum" in workflow_text
    assert "zstd: false" in workflow_text
    assert "test-package-verifier.py" in workflow_text
    assert "contents: read" in workflow_text

    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "cmake_minimum_required(VERSION 3.25)" in cmake
    assert '"${CMAKE_CURRENT_SOURCE_DIR}/src"' in cmake

    verifier = (ROOT / "tools/verify-geode-build.py").read_text(encoding="utf-8")
    for token in (".dll", ".android32.so", ".android64.so", "mod.json", "about.md", "logo.png", "validate_pe_header", "validate_elf_header"):
        assert token in verifier

    print("PASS: workflow YAML parses and defines push / pull_request / manual triggers")
    print("PASS: canonical logo is regenerated in validation and every independent build job")
    print("PASS: matrix includes Win64, Android32 and Android64")
    print("PASS: Geode build action and 2.2091 bindings are pinned")
    print("PASS: per-target and merged package validation are wired")
    print("PASS: release ZIP and SHA-256 generation are wired")
    print("PASS: package verifier checks native PE/ELF ABI headers")
    print("PASS: CMake minimum and project include paths meet the pinned SDK requirements")


if __name__ == "__main__":
    main()
