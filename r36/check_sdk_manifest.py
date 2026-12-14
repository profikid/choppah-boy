#!/usr/bin/env python3
"""Keep BOY's manually compiled SDK source manifest in sync with SDK CMake."""

from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parent
makefile = (root / "Makefile").read_text(encoding="utf-8")
cmake = (root.parent / "sdk" / "CMakeLists.txt").read_text(encoding="utf-8")

target = re.search(
    r"add_library\\(choppah_engine_context_only STATIC(.*?)\\)",
    cmake,
    flags=re.DOTALL,
)
if not target:
    print("Could not locate choppah_engine_context_only in SDK CMakeLists.txt", file=sys.stderr)
    sys.exit(2)

expected = set(re.findall(r"src/engine/[A-Za-z0-9_]+\\.c", target.group(1)))
expected.update(
    {
        "src/engine/adpcm.c",
        "src/engine/brk_math.c",
        "src/engine/brk_split.c",
    }
)

manifest = set(re.findall(r"\\$\\(SDK\\)/(src/engine/[A-Za-z0-9_]+\\.c)", makefile))
missing = sorted(expected - manifest)
extra = sorted(manifest - expected)

if missing or extra:
    if missing:
        print("Missing from BOY SDK_SRC:", *missing, sep="\\n  ", file=sys.stderr)
    if extra:
        print("Not part of SDK context-only target:", *extra, sep="\\n  ", file=sys.stderr)
    sys.exit(1)

if "CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT=1" not in makefile:
    print("BOY must define CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT=1", file=sys.stderr)
    sys.exit(1)

print(f"SDK source manifest matches context-only target ({len(manifest)} translation units).")
