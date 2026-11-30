#!/usr/bin/env python3
"""Builds the Vita manual (sce_sys/manual/NNN.png, 840x500) from the game's How to Play pages.

  python3 tools/scripts/make_vita_manual.py [--snails build-release/apps/snails] [--src assets/src/images]
                                            [--out build/manual]

The pages are the game's own notepads, rendered by `snails --howto` (every topic unlocked) and cut out of the
screenshots. The images come from the game's assets, which are not GPL: write them only to a directory that is not
committed (build/ is ignored). apps/CMakeLists.txt puts them in the .vpk when they exist.
"""
import argparse
import os
import subprocess
import tempfile
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("--snails", default="build-release/apps/snails")
ap.add_argument("--src", default="assets/src/images")
ap.add_argument("--out", default="build/manual")
ap.add_argument("--topics", type=int, default=19)
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)

STEP = 120  # frames per page; the first page is on screen by frame 480
shots = tempfile.mkdtemp(prefix="manual-shots-")
cmd = [a.snails, "--headless", "--frames", str(480 + STEP * a.topics + 10), "--shot-every", str(STEP), "--out", shots,
       "--platform", "PSMobile", "--size", "1920x1088", "--howto"]
for i in range(a.topics - 1):
    cmd += ["--pad", "%d,0x200" % (490 + STEP * i)]  # right shoulder: next page
subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def sky(w, h):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = (int(70 + 110 * t), int(150 + 70 * t), int(235 + 15 * t))
        for x in range(w):
            px[x, y] = c
    return img.convert("RGBA")


scene = Image.open(os.path.join(a.src, "intro2-1.png")).convert("RGBA").crop((0, 40, 1280, 630))
ad = Image.open(os.path.join(a.src, "snails-free-ad.png")).convert("RGBA")
logo = ad.crop((172, 0, 505, 118))


def backdrop():
    bg = sky(840, 500)
    s = scene.resize((840, round(scene.height * 840 / scene.width)), Image.LANCZOS)
    bg.alpha_composite(s, (0, 500 - s.height))
    return bg


def save(im, n):
    im.convert("RGB").quantize(256, method=Image.MEDIANCUT, dither=Image.NONE).save(
        os.path.join(a.out, "%03d.png" % n), optimize=True)


# 001: the cover.
cover = backdrop()
lg = logo.resize((600, round(logo.height * 600 / logo.width)), Image.LANCZOS)
cover.alpha_composite(lg, ((840 - 600) // 2, 70))
save(cover, 1)

# 002..: one How to Play page each; the notepad (inside the board) cut out of the screenshot.
n = 2
last = None
for k in range(a.topics):
    f = os.path.join(shots, "frame_%05d.png" % (480 + STEP * k))
    if not os.path.exists(f):
        break
    pad = Image.open(f).convert("RGBA").crop((650, 350, 1262, 692))
    if last is not None and list(pad.getdata()) == last:
        break  # wrapped around
    last = list(pad.getdata())
    page = backdrop()
    w = 760
    pad = pad.resize((w, round(pad.height * w / pad.width)), Image.LANCZOS)
    page.alpha_composite(pad, ((840 - w) // 2, (500 - pad.height) // 2 - 6))
    save(page, n)
    n += 1
print("wrote %d pages to %s" % (n - 1, a.out))
