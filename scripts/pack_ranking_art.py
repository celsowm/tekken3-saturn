#!/usr/bin/env python3
"""Pack the ranking's three page headers from the local USA disc.

Input (private, from scripts/psx_disc_import.py --extract-ids 11): ranking.ovl (record 11).
The rules follow Tekken3Remake (n0madic, PolyForm Noncommercial 1.0.0; see NOTICE.md),
docs/research/formats/overlay-images.md and docs/research/code/modes.md (Ranking screen): a
three-member archive of compressed TIMs (Rev.1 0x800B96B4), one per page, each 128 x 144 8-bit at
VRAM (384, 0). A member holds a 368 x 48 banner cut in three 128-wide slices stacked down the
picture. Output is private and never enters git.

  RANKHEAD.BIN  per page: 60 RGB555 words (big endian, bit 15 set) and 352 x 45 bytes, codes 1..60 (the
                banner at the menu's 352 x 448 scale; the menu keeps all three in its two portrait slots, 180
                sprite colours, and draws them at 2x across, opaque).
"""
import argparse
import struct
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/Tekken3Remake/tools/research'))
sys.path.insert(0, str(ROOT / 'scripts'))
import overlay_images  # noqa: E402
import pack_menu_art as menu  # noqa: E402

USA_SCREEN_OVERLAY = 0x800B8D58
BANNER_W, SLICE_W, SLICE_H = 368, 128, 48
OUT_W, OUT_H, COLOURS = 352, 45, 60        # 368 x 48 at the menu's 352/368 across and 448/480 down


def banners(record, tmp):
    found = [f for f in overlay_images.scan(Path(record).read_bytes(), USA_SCREEN_OVERLAY)
             if f.archive and len(f.tims) == 3]
    if len(found) != 1:
        raise SystemExit(f'{record}: expected one three-member archive (the ranking headers)')
    pictures = []
    for tim in found[0].tims:
        sheet = menu.tim_image(tim, tmp).convert('RGB')
        if sheet.size != (SLICE_W, 3 * SLICE_H):
            raise SystemExit(f'{record}: header member is {sheet.size}, expected 128 x 144')
        banner = Image.new('RGB', (3 * SLICE_W, SLICE_H))
        for k in range(3):
            banner.paste(sheet.crop((0, k * SLICE_H, SLICE_W, (k + 1) * SLICE_H)), (k * SLICE_W, 0))
        pictures.append(banner.crop((0, 0, BANNER_W, SLICE_H)))
    return pictures


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument('--ranking', type=Path, required=True, help='ranking.ovl (USA record 11)')
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    blob = b''
    with tempfile.TemporaryDirectory() as tmp:
        pictures = banners(a.ranking, tmp)
    for i, banner in enumerate(pictures):
        small = banner.resize((OUT_W, OUT_H), Image.Resampling.LANCZOS).convert('RGBA')
        indices, words = menu.quantise(small, COLOURS, True)   # opaque: every pixel gets a code
        blob += struct.pack(f'>{COLOURS}H', *words) + indices.tobytes()
        banner.save(a.out / f'ranking-head-{i}.png')
    (a.out / 'RANKHEAD.BIN').write_bytes(blob)


if __name__ == '__main__':
    main()
