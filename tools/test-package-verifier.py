#!/usr/bin/env python3
"""Exercise the .geode package verifier with synthetic PE/ELF test fixtures."""
from __future__ import annotations

import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERIFIER = ROOT / "tools" / "verify-geode-build.py"
MOD = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
MOD_ID = MOD["id"]


def pe_x64() -> bytes:
    header = bytearray(160)
    header[:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x80)
    header[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", header, 0x84, 0x8664)
    return bytes(header) + bytes(1500)


def elf32_arm() -> bytes:
    header = bytearray(64)
    header[:4] = b"\x7fELF"
    header[4:6] = bytes((1, 1))
    struct.pack_into("<H", header, 18, 40)
    return bytes(header) + bytes(1500)


def elf64_aarch64() -> bytes:
    header = bytearray(64)
    header[:4] = b"\x7fELF"
    header[4:6] = bytes((2, 1))
    struct.pack_into("<H", header, 18, 183)
    return bytes(header) + bytes(1500)


BINARIES = {
    "Win64": {f"{MOD_ID}.dll": pe_x64()},
    "Android32": {f"{MOD_ID}.android32.so": elf32_arm()},
    "Android64": {f"{MOD_ID}.android64.so": elf64_aarch64()},
}


def write_package(folder: Path, binaries: dict[str, bytes]) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    package = folder / f"{MOD_ID}.geode"
    with zipfile.ZipFile(package, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("mod.json", json.dumps(MOD))
        archive.writestr("about.md", "test package")
        archive.writestr("logo.png", b"\x89PNG\r\n\x1a\n" + bytes(128))
        archive.writestr("resources/test.bin", bytes(1800))
        for name, data in binaries.items():
            archive.writestr(name, data)


def run(target: str, folder: Path, expect_success: bool) -> None:
    result = subprocess.run(
        [sys.executable, str(VERIFIER), "--target", target, "--package-dir", str(folder)],
        text=True,
        capture_output=True,
        check=False,
    )
    if expect_success and result.returncode != 0:
        raise AssertionError(f"{target} verifier failed unexpectedly:\n{result.stdout}\n{result.stderr}")
    if not expect_success and result.returncode == 0:
        raise AssertionError(f"{target} verifier accepted an invalid package")
    print(f"PASS: verifier fixture {target} {'accepted' if expect_success else 'rejected'}")


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="ill-geode-package-tests-") as temp:
        root = Path(temp)
        platform_packages: list[tuple[str, Path]] = []
        merged: dict[str, bytes] = {}
        for target, binaries in BINARIES.items():
            folder = root / target
            write_package(folder, binaries)
            run(target, folder, True)
            platform_packages.append((target, folder))
            merged.update(binaries)

        combined = root / "Combined"
        write_package(combined, merged)
        run("Combined", combined, True)

        bad = root / "WrongABI"
        write_package(bad, {f"{MOD_ID}.android32.so": elf64_aarch64()})
        run("Android32", bad, False)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
