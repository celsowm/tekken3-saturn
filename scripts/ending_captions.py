#!/usr/bin/env python3
"""The caption overlays the original draws over five ending movies, read from the USA disc's ending.ovl.

ending.ovl (BNS record 301) holds the caption records, the timelines, the palettes and the 4-bit bitmaps
(third_party/Tekken3Remake docs/research/formats/sound-and-video.md, "Movie captions"; its player is
tools/research/movie_captions.py). The USA set numbers 1-5 caption these movie descriptors (3 + character):
8 (Nina) set 2, 10 (Xiaoyu) set 1, 11 (Eddy) set 3, 14 (Bryan's slot) set 5 and 19 (Gun Jack) set 4.

`captions_for(character)` returns [(first_frame, last_frame, png_path, x, y)] for ffmpeg's overlay filter;
the pictures are RGBA PNGs written to the given directory. A palette entry with the blend flag makes the pixel
((movie >> 1) + colour) >> 1, which an overlay reproduces as alpha 0.75 over colour * 2/3.

    scripts/ending_captions.py [--out DIR]     writes every caption as a PNG and prints the timelines

Private output (game data, git-ignored). Nothing here is written under the repository.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import psx_disc_import as disc_import  # noqa: E402
import psx_movie  # noqa: E402

BNS_RECORD = 301                     # ending.ovl in TEKKEN3.BNS of the USA disc
OVERLAY_BASE = 0x800B8D58            # the USA screen overlay's load address
RECORD_SIGNATURE = struct.pack('<I8h', 0, 0, 170, 0, 256, 44, 128, 0, 0)
BLIT_SIGNATURE = bytes.fromhex('8220040040200400')
CAPTION_SET = {5: 2, 7: 1, 8: 3, 11: 5, 16: 4}      # character -> USA caption set
PALETTE_BLOCK = {0: 0, 2: 1, 3: 2}


def read_overlay(track1=psx_movie.TRACK1):
    inventory = json.loads((ROOT / 'assets/imported/tekken3-usa/inventory.json').read_text())
    record = next(r for r in inventory['records'] if r['id'] == BNS_RECORD)
    with disc_import.Disc(track1) as disc:
        _, bns_lba, _, _ = disc.find('TEKKEN3', 'TEKKEN3.BNS')
    raw, out = psx_movie.RAW, bytearray()
    with track1.open('rb') as handle:
        for sector in range((record['bytes'] + 2047) // 2048):
            handle.seek((bns_lba + record['bns_lba'] + sector) * raw + psx_movie.USER)
            out += handle.read(2048)
    return bytes(out[:record['bytes']])


def tables(ovl):
    records = ovl.index(RECORD_SIGNATURE)
    count = 0
    while struct.unpack_from('<Hh', ovl, records + 0x14 * count) != (0, -1):
        count += 1
    timeline = records + 0x14 * count
    sets, at = [], timeline
    while True:
        frame, caption = struct.unpack_from('<Hh', ovl, at)
        at += 4
        if frame == 0xFFFF:
            if struct.unpack_from('<Hh', ovl, at) != (0, -1):
                break
            continue
        if frame == 0:
            sets.append([])
        sets[-1].append((frame, caption))
    blit = ovl.index(BLIT_SIGNATURE)
    high = struct.unpack_from('<I', ovl, blit - 4)[0] & 0xFFFF
    low = struct.unpack_from('<h', ovl, blit + 12)[0]
    pointer = ((high << 16) + low) & 0xFFFFFFFF
    bitmaps = struct.unpack_from('<I', ovl, pointer - OVERLAY_BASE)[0] - OVERLAY_BASE
    return {'records': records, 'count': count, 'sets': sets, 'palettes': at, 'bitmaps': bitmaps}


def caption_image(ovl, t, index):
    """(RGBA image, x, y) of caption `index`, cropped to the columns the original draws."""
    from PIL import Image
    offset, x0, y, first, width, height, _stride, palette, _ = struct.unpack_from(
        '<I8h', ovl, t['records'] + 0x14 * index)
    data = ovl[t['bitmaps'] + offset:t['bitmaps'] + offset + 128 * height]
    block = t['palettes'] + 0x80 * PALETTE_BLOCK[palette]
    image = Image.new('RGBA', (256, height), (0, 0, 0, 0))
    pixels = image.load()
    for row in range(height):
        for col in range(256):
            nib = data[row * 128 + col // 2] >> (4 * (col & 1)) & 0xF
            if not nib:
                continue
            r, g, b, flag = ovl[block + 8 * nib:block + 8 * nib + 4]
            pixels[col, row] = (r * 2 // 3, g * 2 // 3, b * 2 // 3, 191) if flag else (r, g, b, 255)
    image = image.crop((first, 0, first + width, height))
    return image, x0 + first, y


def captions_for(character, out, ovl=None):
    """Overlay entries for `character`'s ending: (first frame, last frame or None, PNG path, x, y)."""
    if character not in CAPTION_SET:
        return []
    ovl = ovl or read_overlay()
    t = tables(ovl)
    timeline = t['sets'][CAPTION_SET[character] - 1]
    out.mkdir(parents=True, exist_ok=True)
    entries = []
    for i, (frame, caption) in enumerate(timeline):
        if caption < 0:
            continue
        end = next((f for f, _ in timeline[i + 1:] if f > frame), None)
        image, x, y = caption_image(ovl, t, caption)
        path = out / f'caption_{caption:02d}.png'
        image.save(path)
        entries.append((frame, end, path, x, y))
    return entries


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--out', type=Path, default=ROOT / 'build/ending-captions')
    args = p.parse_args()
    ovl = read_overlay()
    t = tables(ovl)
    print(f"{t['count']} captions, {len(t['sets'])} sets")
    for number, entries in enumerate(t['sets'], 1):
        print(f'set {number}: {entries}')
    for character in sorted(CAPTION_SET):
        for entry in captions_for(character, args.out, ovl):
            print(character, entry)


if __name__ == '__main__':
    main()
