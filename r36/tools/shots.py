#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Photographs the real program on every screen in screens.txt: shots.py [--res WxH] [--samples DIR] [--only NAME] OUT
Needs a built build/choppah.host and Pillow. Fails if a screen can't be taken. Writes OUT/NAME.png and OUT/screens.tsv."""
import argparse, os, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent


def script(words, shot):
    """screens.txt's words as the program's CHOPPAH_SCRIPT (ms:command, ...)"""
    at, out = 600, []

    def add(cmd, then):
        nonlocal at
        out.append(f"{at}:{cmd}")
        at += then
    add("tap=R2", 300)                                  # playing
    for w in words:
        k, _, v = w.partition("=")
        if k == "wait":
            at += int(v)
        elif k == "page" or k == "nav":
            hold = "SELECT" if k == "page" else "START"
            add(f"down={hold}", 120), add(f"tap={v}", 220), add(f"up={hold}", 200)
        else:
            add(w, 220)
    at += 300
    add(f"shot={shot}", 150)
    add("quit", 0)
    return ",".join(out), at


def take(name, words, args, out):
    tmp = Path(tempfile.mkdtemp(prefix="choppah-shot-"))
    bmp = tmp / f"{name}.bmp"
    s, ms = script(words, bmp)
    env = dict(os.environ, CHOPPAH_SCRIPT=s, CHOPPAH_DATA=str(tmp / "data"), CHOPPAH_SAMPLES=str(args.samples),
               CHOPPAH_RES=args.res, CHOPPAH_SECONDS=str(ms // 1000 + 8), CHOPPAH_MIDI_DEV="none", TZ="UTC",
               SDL_VIDEODRIVER=os.environ.get("SDL_VIDEODRIVER", "dummy"), SDL_AUDIODRIVER="dummy")
    run = subprocess.run([str(args.app)], env=env, capture_output=True, text=True, timeout=ms / 1000 + 30)
    ok = run.returncode == 0 and bmp.is_file()
    if ok:
        Image.open(bmp).convert("RGB").save(out / f"{name}.png", optimize=True)
    else:
        print(f"{name}: not taken (exit {run.returncode})\n{run.stdout[-800:]}{run.stderr[-800:]}", file=sys.stderr)
    shutil.rmtree(tmp, ignore_errors=True)
    return ok


ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("out", type=Path)
ap.add_argument("--res", default="720x720")
ap.add_argument("--samples", type=Path, default=HERE.parent / "samples")
ap.add_argument("--app", type=Path, default=HERE.parent / "build/choppah.host")
ap.add_argument("--only")
a = ap.parse_args()
a.app, a.samples = a.app.resolve(), a.samples.resolve()
a.out.mkdir(parents=True, exist_ok=True)
screens = []
for line in (HERE / "screens.txt").read_text().splitlines():
    if line.strip() and not line.startswith("#"):
        name, title, words = (x.strip() for x in line.split("|"))
        if not a.only or a.only in name:
            screens.append((name, title, words.split()))
if not screens or len({s[0] for s in screens}) != len(screens):
    sys.exit("screens.txt: nothing to take, or a name twice")
with ThreadPoolExecutor(max_workers=2) as pool:
    done = list(pool.map(lambda s: take(s[0], s[2], a, a.out), screens))
(a.out / "screens.tsv").write_text("".join(f"{n}\t{t}\n" for n, t, _ in screens))
sys.exit(0 if all(done) else 1)
