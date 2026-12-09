#!/usr/bin/env python3
"""Fail CI unless Geode produced a readable package with the right native ABI."""
from __future__ import annotations

import argparse
import json
from pathlib import Path, PurePosixPath
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def expected_platforms(target: str) -> dict[str, tuple[str, str]]:
    """Map binary suffix to expected native file format / architecture."""
    if target == "Win64":
        return {".dll": ("PE", "x86_64")}
    if target == "Android32":
        return {".android32.so": ("ELF32", "arm")}
    if target == "Android64":
        return {".android64.so": ("ELF64", "aarch64")}
    if target == "Combined":
        return {
            ".dll": ("PE", "x86_64"),
            ".android32.so": ("ELF32", "arm"),
            ".android64.so": ("ELF64", "aarch64"),
        }
    raise ValueError(f"Unsupported target: {target}")


def validate_pe_header(data: bytes) -> str:
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError("missing DOS MZ header")
    pe_offset = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_offset + 6 > len(data) or data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise ValueError("missing PE signature")
    machine = struct.unpack_from("<H", data, pe_offset + 4)[0]
    if machine != 0x8664:
        raise ValueError(f"unexpected PE machine 0x{machine:04x}; expected AMD64 (0x8664)")
    return "PE x86_64"


def validate_elf_header(data: bytes, expected_class: int, expected_machine: int) -> str:
    if len(data) < 20 or data[:4] != b"\x7fELF":
        raise ValueError("missing ELF magic")
    elf_class, encoding = data[4], data[5]
    if elf_class != expected_class:
        raise ValueError(f"ELF class {elf_class}; expected {expected_class}")
    if encoding != 1:
        raise ValueError(f"ELF endianness {encoding}; expected little-endian (1)")
    machine = struct.unpack_from("<H", data, 18)[0]
    if machine != expected_machine:
        raise ValueError(f"unexpected ELF machine {machine}; expected {expected_machine}")
    return "ELF32 ARM" if expected_class == 1 else "ELF64 AArch64"


def validate_binary(data: bytes, kind: str) -> str:
    if kind == "PE":
        return validate_pe_header(data)
    if kind == "ELF32":
        return validate_elf_header(data, 1, 40)  # EM_ARM
    if kind == "ELF64":
        return validate_elf_header(data, 2, 183)  # EM_AARCH64
    raise ValueError(f"Unsupported binary kind: {kind}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--target", required=True, choices=("Win64", "Android32", "Android64", "Combined"))
    parser.add_argument("--package-dir", required=True, type=Path)
    args = parser.parse_args()

    manifest = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
    mod_id = manifest["id"]
    package_dir = args.package_dir.resolve()
    packages = sorted(package_dir.glob("*.geode"))
    if len(packages) != 1:
        raise SystemExit(f"FAIL: expected exactly one .geode file in {package_dir}, found {len(packages)}")

    package = packages[0]
    if package.stat().st_size < 1024:
        raise SystemExit(f"FAIL: package is unexpectedly small: {package} ({package.stat().st_size} bytes)")

    try:
        with zipfile.ZipFile(package) as archive:
            entries = [info for info in archive.infolist() if not info.is_dir()]
            names = {info.filename for info in entries}
            if "mod.json" not in names:
                raise ValueError("package is missing root mod.json")
            if "about.md" not in names or "logo.png" not in names:
                raise ValueError("package is missing about.md or logo.png")

            expected = expected_platforms(args.target)
            root_entries = {
                PurePosixPath(info.filename).name: info
                for info in entries
                if "/" not in info.filename
            }
            checked: list[str] = []
            for suffix, (kind, _arch) in expected.items():
                binary_name = next(
                    (
                        name for name, info in root_entries.items()
                        if name.startswith(mod_id + ".") and name.endswith(suffix) and info.file_size > 0
                    ),
                    None,
                )
                if binary_name is None:
                    raise ValueError(f"missing non-empty native binary with suffix {suffix}")
                info = root_entries[binary_name]
                if info.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                    raise ValueError(
                        f"{binary_name} uses unsupported compression method {info.compress_type}; "
                        "CI keeps native binaries ZIP-readable for ABI verification"
                    )
                with archive.open(info, "r") as stream:
                    header = stream.read(4096)
                checked.append(f"{binary_name}: {validate_binary(header, kind)}")
    except (OSError, zipfile.BadZipFile, RuntimeError, NotImplementedError, ValueError) as exc:
        raise SystemExit(f"FAIL: invalid {args.target} Geode package {package.name}: {exc}") from exc

    print(f"PASS: {args.target} Geode package: {package.name} ({package.stat().st_size} bytes)")
    print("PASS: root package metadata: mod.json, about.md, logo.png")
    for binary in checked:
        print(f"PASS: native ABI verified: {binary}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
