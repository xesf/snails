#!/usr/bin/env python3
"""Builds the Vita LiveArea art (icon0, bg0, startup) from the game's own images.

  python3 tools/scripts/make_vita_livearea.py [--src assets/src/images] [--out build/livearea]

The images are derived from the game's assets, which are not GPL: write them only to a directory that is
not committed (build/ is ignored). apps/CMakeLists.txt puts them in the .vpk when they exist.
"""
import argparse
import os
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("--src", default="assets/src/images")
ap.add_argument("--out", default="build/livearea")
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)

scene = Image.open(os.path.join(a.src, "intro2-1.png")).convert("RGBA")  # hills, the snail king and the sign
scene = scene.crop((0, 40, 1280, 630))  # without the "press any button" captions on the top rows
ad = Image.open(os.path.join(a.src, "snails-free-ad.png")).convert("RGBA")
logo = ad.crop((172, 0, 505, 118))  # the leaf logo, without the "Free" sign


def sky(w, h):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = (int(70 + 110 * t), int(150 + 70 * t), int(235 + 15 * t))
        for x in range(w):
            px[x, y] = c
    return img.convert("RGBA")


def save(im, name):
    # The Vita installer rejects anything but 8-bit paletted PNGs here (error 0x8010113D).
    im.convert("RGB").quantize(256, method=Image.MEDIANCUT, dither=Image.NONE).save(
        os.path.join(a.out, name), optimize=True)


def scaled(im, w=None, h=None):
    if w is None:
        w = round(im.width * h / im.height)
    if h is None:
        h = round(im.height * w / im.width)
    return im.resize((w, h), Image.LANCZOS)


# bg0.png 840x500: the hills along the bottom.
bg = sky(840, 500)
s = scaled(scene, w=840)
bg.alpha_composite(s, (0, 500 - s.height))
save(bg, "bg0.png")

# pic0.png 960x544: the picture behind the game's entry on the home screen.
pic = sky(960, 544)
s = scaled(scene, w=960)
pic.alpha_composite(s, (0, 544 - s.height))
save(pic, "pic0.png")

# startup.png 280x158: the logo over the hills.
st = sky(280, 158)
s = scaled(scene.crop((200, 150, 960, 590)), w=280)
st.alpha_composite(s, (0, 158 - s.height))
lg = scaled(logo, w=232)
st.alpha_composite(lg, ((280 - lg.width) // 2, 6))
save(st, "startup.png")

# icon0.png 128x128: the snail king on the hill.
ic = sky(128, 128)
king = scene.crop((500, 190, 760, 450))  # 260x260 around the crowned snail
king = scaled(king, w=128)
ic.alpha_composite(king, (0, 0))
save(ic, "icon0.png")
print("wrote", ", ".join(sorted(os.listdir(a.out))), "to", a.out)
