#!/usr/bin/env python3
"""Diff two directories of frame_NNNNN.png screenshots (for example the software renderer's
`snails --headless` against a GPU backend's scripted window run). Prints, per frame, how many pixels
differ and by how much, and writes diff_NNNNN.png (differences amplified) into the second directory.
Exits 1 if a frame differs by more than filtering rounding: more than 0.5% of pixels off by more
than 2, the same tolerance as `snails-viewer --compare`. Needs Pillow."""
import sys
from pathlib import Path
from PIL import Image, ImageChops

def main(a_dir, b_dir):
    a_dir, b_dir = Path(a_dir), Path(b_dir)
    failed = False
    for a_path in sorted(a_dir.glob("frame_*.png")):
        b_path = b_dir / a_path.name
        if not b_path.exists():
            print(f"{a_path.name}: missing in {b_dir}")
            failed = True
            continue
        a = Image.open(a_path).convert("RGB")
        b = Image.open(b_path).convert("RGB")
        if a.size != b.size:
            print(f"{a_path.name}: size {a.size} != {b.size}")
            failed = True
            continue
        diff = ImageChops.difference(a, b)
        px = list(diff.getdata())
        differ = sum(1 for p in px if max(p) > 0)
        large = sum(1 for p in px if max(p) > 2)
        worst = max((max(p) for p in px), default=0)
        pct = 100.0 * large / len(px)
        ok = pct <= 0.5
        failed |= not ok
        print(f"{a_path.name}: {differ} pixels differ, {large} by more than 2 ({pct:.3f}%), max {worst}: "
              f"{'ok' if ok else 'DIFFERENT'}")
        diff.point(lambda v: min(255, v * 8)).save(b_dir / a_path.name.replace("frame_", "diff_"))
    return 1 if failed else 0

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: compare_frames.py REFERENCE_DIR OTHER_DIR")
    sys.exit(main(sys.argv[1], sys.argv[2]))
