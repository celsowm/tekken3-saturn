#!/usr/bin/env python3
"""Tile a run's frame-N.png screenshots, in field order, into one picture.

    scripts/contact_sheet.py build/coldboot-a sheet.png [--columns 6] [--width 240] [--from N] [--to N]
"""
import argparse
import re
from pathlib import Path

from PIL import Image


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('folder', type=Path)
    p.add_argument('out', type=Path)
    p.add_argument('--columns', type=int, default=6)
    p.add_argument('--width', type=int, default=240)
    p.add_argument('--from', dest='first', type=int, default=0)
    p.add_argument('--to', dest='last', type=int, default=1 << 30)
    a = p.parse_args()
    frames = sorted((int(m.group(1)), f) for f in a.folder.glob('frame-*.png')
                    if (m := re.fullmatch(r'frame-(\d+)\.png', f.name)) and a.first <= int(m.group(1)) <= a.last)
    if not frames:
        raise SystemExit(f'no frame-N.png in {a.folder}')
    height = a.width * 7 // 10
    rows = (len(frames) + a.columns - 1) // a.columns
    sheet = Image.new('RGB', (a.width * min(a.columns, len(frames)), height * rows))
    for i, (_, path) in enumerate(frames):
        sheet.paste(Image.open(path).convert('RGB').resize((a.width, height)),
                    ((i % a.columns) * a.width, (i // a.columns) * height))
    sheet.save(a.out)
    print(f'{len(frames)} frames, fields {frames[0][0]}-{frames[-1][0]}')


if __name__ == '__main__':
    main()
