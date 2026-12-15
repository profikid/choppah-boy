#!/usr/bin/env python3
"""Enforce the native BOY -> public, context-only CHOPPAH SDK boundary."""

from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
SDK = REPO / "sdk"
ERRORS = []

def fail(message):
    ERRORS.append(message)

# BOY must have exactly one submodule, and it must be the SDK.
modules = (REPO / ".gitmodules").read_text(encoding="utf-8")
submodule_paths = re.findall(r"(?m)^\s*path\s*=\s*(.+?)\s*$", modules)
if submodule_paths != ["sdk"]:
    fail(f"expected exactly the sdk submodule; found {submodule_paths!r}")

try:
    gitlink = subprocess.check_output(
        ["git", "ls-tree", "HEAD", "sdk"], cwd=REPO, text=True
    ).strip()
except (OSError, subprocess.CalledProcessError) as exc:
    gitlink = ""
    fail(f"could not inspect pinned SDK gitlink: {exc}")
if not re.match(r"^160000 commit [0-9a-f]{40}\s+sdk$", gitlink):
    fail(f"sdk must be a pinned git submodule commit; got {gitlink!r}")

# The hand-maintained BOY source list must be exactly the SDK's public context-only
# target plus the three stateless utility translation units it consumes.
cmake_path = SDK / "CMakeLists.txt"
if not cmake_path.is_file():
    fail("SDK CMakeLists.txt is unavailable (submodule not checked out)")
else:
    cmake = cmake_path.read_text(encoding="utf-8")
    target = re.search(
        r"add_library\(choppah_engine_context_only STATIC(.*?)\)",
        cmake,
        flags=re.DOTALL,
    )
    if not target:
        fail("SDK context-only target is missing from CMakeLists.txt")
    else:
        expected = set(re.findall(r"src/engine/[A-Za-z0-9_]+\.c", target.group(1)))
        expected.update({
            "src/engine/adpcm.c",
            "src/engine/brk_math.c",
            "src/engine/brk_split.c",
        })
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        actual = set(re.findall(r"\$\(SDK\)/(src/engine/[A-Za-z0-9_]+\.c)", makefile))
        if actual != expected:
            fail(
                "BOY SDK_SRC differs from SDK context-only target; "
                f"missing={sorted(expected - actual)}, extra={sorted(actual - expected)}"
            )

makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
if "CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT=1" not in makefile:
    fail("BOY must compile with CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT=1")

# Scan application and test code, not vendored SDK sources, generated output or
# documentation. BOY may use the SDK's public context APIs and stateless helpers;
# stateful singleton calls are forbidden.
source_files = [
    path for path in ROOT.rglob("*")
    if path.is_file()
    and path.suffix.lower() in {".c", ".h", ".inc"}
    and "build" not in path.parts
    and "dist" not in path.parts
]
for path in source_files:
    content = path.read_text(encoding="utf-8", errors="replace")
    rel = path.relative_to(REPO).as_posix()
    code = re.sub(r"/\*.*?\*/|//[^\n]*", "", content, flags=re.DOTALL)
    forbidden = re.search(
        r"(?:fm1-base|plat_host|PLAT_WEB|fm1/|simulator)",
        code,
        flags=re.IGNORECASE,
    )
    if forbidden:
        fail(f"{rel}: forbidden FM-1/platform/simulator reference: {forbidden.group(0)}")

# Derive legacy function names from the SDK's own public header so this check
# follows API growth instead of relying on a stale hand-written denylist.
header = SDK / "include/choppah/engine/brk.h"
if header.is_file():
    declarations = set(re.findall(
        r"\b(brk_[A-Za-z0-9_]+)\s*\(", header.read_text(encoding="utf-8")
    ))
    stateless = {
        "brk_glitch_kind", "brk_glitch_parts",
        "brk_keyset_defaults", "brk_padset_defaults", "brk_slicefx_defaults",
    }
    legacy = {name for name in declarations if not name.endswith("_ctx") and name not in stateless}
    for path in source_files:
        content = re.sub(r"/\*.*?\*/|//[^\n]*", "", path.read_text(encoding="utf-8", errors="replace"), flags=re.DOTALL)
        for match in re.finditer(r"\b(brk_[A-Za-z0-9_]+)\s*\(", content):
            name = match.group(1)
            if name in legacy:
                rel = path.relative_to(REPO).as_posix()
                fail(f"{rel}: legacy singleton API call {name}()")
else:
    fail("SDK public brk.h is unavailable for legacy API audit")

if ERRORS:
    print("CHOPPAH BOY SDK boundary audit FAILED:", file=sys.stderr)
    for error in ERRORS:
        print(f"  - {error}", file=sys.stderr)
    sys.exit(1)

print(
    f"CHOPPAH BOY SDK boundary audit passed: {len(source_files)} C/header files, "
    "one pinned SDK submodule, exact context-only source manifest, no legacy singleton calls."
)
