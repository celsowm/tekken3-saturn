#!/usr/bin/env python3
"""Pack the Team Battle result screen's background from the local USA disc.

Inputs (private): result.ovl (USA record 302) and SLUS_004.02. The screen is the gradient backdrop with
the scrolling banner of FUN_800F18FC (docs/research/code/modes.md "Backgrounds"; tools/research/draw_sim.py
result_banner): seven 24 x 40 pieces of the system textures (4-bit, texture page x 896, CLUT row 506)
doubled to 48 x 80 and dimmed to 0x60/0x80, in a strip at y 95 that repeats every 384; and under a band
(y 203..245, flat 0x60 subtracted) the string THE KING OF IRON FIST TOURNAMENT 3 in font 2, colour 6.
The gradient's stops are measured from the PS1 capture (docs/reference/ps1-team-result.png). The scroll
phases are those of that capture. Output is private and never enters git.

  TEAMBG.BIN    'T3BG0001' as in pack_menu_art.py, at the menu's 352 x 448.
"""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/Tekken3Remake/tools/research'))
sys.path.insert(0, str(ROOT / 'scripts'))
import pack_menu_art as menu  # noqa: E402
import system_textures  # noqa: E402

TILE_TABLE = 0x4C0               # USA 0x800B9218 - 0x800B8D58 (Rev.1 BANNER_TILES 0x800B9838)
STRIP_Y, STRIP_PHASE, STRIP_PERIOD = 95, 242, 0x180
BAND_Y0, BAND_Y1, BAND_SUBTRACT = 203, 246, 0x60
TEXT = 'THE KING OF IRON FIST TOURNAMENT 3'
TEXT_X = -311
TEXT_COLOUR = 6 + 32             # font 2, colour 6
# The gradient behind everything: black, a flat red bar at y 24..55, then red rising from y 276.
BOTTOM = ((276, (0, 0, 0)), (288, (16, 0, 0)), (300, (32, 0, 0)), (312, (57, 8, 0)), (324, (82, 8, 0)),
          (336, (106, 16, 0)), (348, (131, 16, 8)), (360, (156, 24, 8)), (372, (172, 32, 8)),
          (384, (197, 32, 16)), (396, (222, 41, 16)), (408, (238, 49, 24)), (420, (238, 82, 65)),
          (432, (238, 115, 98)), (444, (246, 148, 139)), (456, (246, 180, 172)), (467, (255, 222, 213)))


def rgb(word):
    return ((word & 31) * 8, ((word >> 5) & 31) * 8, ((word >> 10) & 31) * 8)


def gradient():
    picture = np.zeros((480, 368, 3), np.uint8)
    picture[24:56] = (230, 41, 16)
    for (y0, c0), (y1, c1) in zip(BOTTOM, BOTTOM[1:]):
        for y in range(y0, y1 + 1):
            t = (y - y0) / (y1 - y0)
            picture[y] = [round(a + (b - a) * t) for a, b in zip(c0, c1)]
    picture[468:] = 0
    return picture


def piece(vram, word):
    """One 24 x 40 texture window doubled to 48 x 80: RGB, alpha (texel 0 is transparent), dimmed."""
    u, v, clut = word & 255, (word >> 8) & 255, word >> 16
    cx, cy = (clut & 63) * 16, clut >> 6
    out = np.zeros((40, 24, 4), np.uint8)
    for y in range(40):
        for x in range(24):
            texel = u + x
            index = (int(vram[v + y, 896 + texel // 4]) >> ((texel % 4) * 4)) & 15
            colour = int(vram[cy, cx + index])
            if colour:
                out[y, x] = (*[c * 0x60 // 0x80 for c in rgb(colour)], 255)
    return out.repeat(2, axis=0).repeat(2, axis=1)


def team_picture(record, exe):
    ovl = Path(record).read_bytes()
    words = struct.unpack_from('<7I', ovl, TILE_TABLE)
    if any(w >> 16 != 0x7E9A for w in words):
        raise SystemExit(f'{record}: the banner tile table is not at {TILE_TABLE:#x}')
    vram = np.frombuffer(bytes(system_textures.build_vram(system_textures.members(exe, 'usa'))),
                         dtype='<u2').reshape(-1, 1024)
    picture = gradient()
    x = STRIP_PHASE - STRIP_PERIOD
    for k in range(7):
        tile, xx = piece(vram, words[k]), x
        while True:
            for dx in range(48):
                if 0 <= xx + dx < 368:
                    column = tile[:, dx]
                    opaque = column[:, 3] > 0
                    picture[STRIP_Y:STRIP_Y + 80][opaque, xx + dx] = column[opaque, :3]
            xx += STRIP_PERIOD
            if xx >= 0x170:
                break
        x += 0x30
    fonts = menu.Fonts(exe)
    glyphs = fonts.render(TEXT, 2)
    palette = fonts.palette(TEXT_COLOUR)
    for y in range(glyphs.shape[0]):
        for x in range(glyphs.shape[1]):
            if glyphs[y, x] and 0 <= TEXT_X + x < 368:
                picture[BAND_Y0 + y, TEXT_X + x] = rgb(palette[glyphs[y, x]])
    band = picture[BAND_Y0:BAND_Y1].astype(int) - BAND_SUBTRACT
    picture[BAND_Y0:BAND_Y1] = np.clip(band, 0, 255).astype(np.uint8)
    return Image.fromarray(picture, 'RGB')


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument('--result', type=Path, required=True, help='result.ovl (USA record 302)')
    p.add_argument('--exe', type=Path, default=ROOT / 'assets/imported/tekken3-usa/SLUS_004.02')
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    picture = team_picture(a.result, a.exe.read_bytes())
    menu.background(picture.resize((menu.W, menu.H), Image.Resampling.LANCZOS), 'TEAMBG.BIN', a.out)
    picture.save(a.out / 'team-result-bg.png')


if __name__ == '__main__':
    main()
