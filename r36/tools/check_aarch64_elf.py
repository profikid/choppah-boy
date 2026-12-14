#!/usr/bin/env python3
"""Validate the linked CHOPPAH BOY executable and PortMaster SDL2 target ABI."""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path


def readelf(*args: str) -> str:
    return subprocess.check_output(["readelf", *args], text=True, stderr=subprocess.STDOUT)


def fail(message: str) -> None:
    raise SystemExit(f"AArch64 ELF check failed: {message}")


def check_machine(binary: Path) -> None:
    header = readelf("-h", str(binary))
    if not re.search(r"Machine:\\s+AArch64", header):
        fail(f"{binary} is not an AArch64 ELF")


def max_glibc_requirement(binary: Path) -> tuple[int, int]:
    version_info = readelf("--version-info", str(binary))
    versions = [
        (int(major), int(minor))
        for major, minor in re.findall(r"GLIBC_(\\d+)\\.(\\d+)", version_info)
    ]
    if not versions:
        fail(f"no GLIBC symbol-version requirements found in {binary}")
    newest = max(versions)
    if newest > (2, 29):
        fail(f"{binary} requires GLIBC_{newest[0]}.{newest[1]}, above the 2.29 target")
    return newest


def main() -> None:
    if len(sys.argv) != 3:
        fail("usage: check_aarch64_elf.py <boy-binary> <portmaster-libSDL2-2.0.so.0>")
    binary, sdl2 = map(Path, sys.argv[1:])
    for path in (binary, sdl2):
        if not path.is_file():
            fail(f"file not found: {path}")
        check_machine(path)

    program_headers = readelf("-l", str(binary))
    if "/lib/ld-linux-aarch64.so.1" not in program_headers:
        fail("expected the glibc AArch64 dynamic loader")

    dynamic = readelf("-d", str(binary))
    needed = set(re.findall(r"Shared library: \\[(.*?)\\]", dynamic))
    if "libSDL2-2.0.so.0" not in needed:
        fail(f"PortMaster SDL2 SONAME missing from DT_NEEDED: {sorted(needed)}")

    app_glibc = max_glibc_requirement(binary)
    sdl_glibc = max_glibc_requirement(sdl2)
    print(
        f"ELF OK: Boy and SDL2 are AArch64; SDL2 is DT_NEEDED; "
        f"max GLIBC app={app_glibc[0]}.{app_glibc[1]}, "
        f"SDL2={sdl_glibc[0]}.{sdl_glibc[1]} (target <=2.29)"
    )


if __name__ == "__main__":
    main()
