#!/usr/bin/env python3
"""Validate the linked CHOPPAH BOY PortMaster executable's target ABI."""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path


def readelf(*args: str) -> str:
    return subprocess.check_output(["readelf", *args], text=True, stderr=subprocess.STDOUT)


def fail(message: str) -> None:
    raise SystemExit(f"AArch64 ELF check failed: {message}")


def main() -> None:
    if len(sys.argv) != 2:
        fail("usage: check_aarch64_elf.py <binary>")
    binary = Path(sys.argv[1])
    if not binary.is_file():
        fail(f"binary not found: {binary}")

    header = readelf("-h", str(binary))
    if not re.search(r"Machine:\s+AArch64", header):
        fail("ELF machine is not AArch64")

    program_headers = readelf("-l", str(binary))
    if "/lib/ld-linux-aarch64.so.1" not in program_headers:
        fail("expected the glibc AArch64 dynamic loader")

    dynamic = readelf("-d", str(binary))
    needed = set(re.findall(r"Shared library: \[(.*?)\]", dynamic))
    if "libSDL2-2.0.so.0" not in needed:
        fail(f"PortMaster SDL2 SONAME missing from DT_NEEDED: {sorted(needed)}")

    version_info = readelf("--version-info", str(binary))
    versions = [
        (int(major), int(minor))
        for major, minor in re.findall(r"GLIBC_(\d+)\.(\d+)", version_info)
    ]
    if not versions:
        fail("no GLIBC symbol-version requirements found")
    newest = max(versions)
    if newest > (2, 29):
        fail(f"requires GLIBC_{newest[0]}.{newest[1]}, above the 2.29 target")

    print(
        f"ELF OK: AArch64, glibc loader, SDL2 DT_NEEDED, "
        f"maximum GLIBC_{newest[0]}.{newest[1]}"
    )


if __name__ == "__main__":
    main()
