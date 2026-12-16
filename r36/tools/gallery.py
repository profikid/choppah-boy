#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Puts the pictures tools/shots.py took (docs/imgs) into the main README, between its gallery markers."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[2]
shots = [l.split("\t", 1) for l in (root / "docs/imgs/screens.tsv").read_text().splitlines()]
rows = []
for i in range(0, len(shots), 3):
    row = shots[i:i + 3] + [("", "")] * (3 - len(shots[i:i + 3]))
    if i == 0:
        rows += ["| | | |", "|---|---|---|"]
    rows.append("| " + " | ".join(f"![{t}](docs/imgs/{n}.png)<br>{t}" if n else "" for n, t in row) + " |")
readme = root / "README.md"
text, n = re.subn(r"(<!-- BOY_SCREEN_GALLERY_START -->).*?(<!-- BOY_SCREEN_GALLERY_END -->)",
                  lambda m: m[1] + "\n" + "\n".join(rows) + "\n" + m[2], readme.read_text(), flags=re.S)
if n != 1:
    raise SystemExit("README gallery markers missing or duplicated")
readme.write_text(text)
