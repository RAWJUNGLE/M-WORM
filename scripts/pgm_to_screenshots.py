#!/usr/bin/env python3
"""Convert the PGM frames of mworm/tests/core/t_ui_shots.c into the manual's PNGs.

The firmware UI draws a 4-bit grey frame (0..15). The screen itself maps those
levels through the palette of GLO > COLOR, so the four COLOR screenshots are
tinted here exactly like app.c's gray_lut: DG1 is white on black, DG2 black on
yellow, MD black on red, MM dark green on light grey.

    scripts/pgm_to_screenshots.py PGMDIR [--out screenshots]

Every PGM becomes PNG named after the frame. Existing files of that name are
overwritten; other files in the output directory are left alone.
"""
import sys
from pathlib import Path

from PIL import Image

# app.c: THEMES[3] = {bg, ink}; DG1 is the plain grey ramp.
THEMES = {
    "DG1": ((0, 0, 0), (255, 255, 255)),
    "DG2": ((0, 0, 0), (229, 242, 28)),
    "MD": ((255, 0, 0), (0, 0, 0)),
    "MM": ((187, 198, 179), (29, 42, 30)),
}


def theme_for(name: str) -> str:
    # Only the COLOR screenshots carry a theme suffix (…_COLOR_MD). Match the
    # suffix, not any substring: a drum engine screen is called 01_OSC_MD_tab1
    # and must stay on the default DG1 palette.
    for key in ("DG1", "DG2", "MD", "MM"):
        if name.endswith("_" + key):
            return key
    return "DG1"


def level(v: int) -> int:
    """8-bit PGM sample (level * 17) back to the 0..15 framebuffer value."""
    return max(0, min(15, (v + 8) // 17))


def convert(src: Path, out: Path) -> None:
    grey = Image.open(src).convert("L")
    src_px = grey.load()
    im = Image.new("RGB", grey.size)
    px = im.load()
    bg, ink = THEMES[theme_for(src.stem)]
    for y in range(grey.height):
        for x in range(grey.width):
            i = level(src_px[x, y])
            px[x, y] = tuple(
                bg[c] + (ink[c] - bg[c]) * i // 15 for c in range(3)
            )
    im.save(out / (src.stem + ".png"))


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    pgm_dir = Path(sys.argv[1])
    out = Path("screenshots")
    args = sys.argv[2:]
    if args[:1] == ["--out"]:
        out = Path(args[1])
    out.mkdir(parents=True, exist_ok=True)
    frames = sorted(pgm_dir.glob("*.pgm"))
    if not frames:
        print(f"no PGM files in {pgm_dir}")
        return 1
    for src in frames:
        convert(src, out)
    print(f"{len(frames)} PNGs -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
