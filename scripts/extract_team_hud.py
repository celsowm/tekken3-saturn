#!/usr/bin/env python3
"""Extract Team Battle's live and defeated HUD icons from the local USA disc."""
import argparse
import hashlib
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/Tekken3Remake/tools/research'))
import system_textures  # noqa: E402
from extract_psx_hud import extract  # noqa: E402
from psx_disc_import import US_EXE_SHA  # noqa: E402

# FUN_800B1C2C: texture page 0x1F, u=0x40..0x49, v=0xE0..0xF7;
# CLUTs 0x7ED0/0x7ED1 are active/defeated. See Tekken3Remake draw_sim.py.
SPECS = (('team_live', 960, 256, 0x40, 0xE0, 10, 24, 0x7ED0),
         ('team_defeated', 960, 256, 0x40, 0xE0, 10, 24, 0x7ED1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--hud', type=Path, required=True, help='base HUD.BIN')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    exe = args.exe.read_bytes()
    if hashlib.sha256(exe).hexdigest() != US_EXE_SHA:
        raise SystemExit('requires the fingerprinted USA SLUS_004.02')
    vram = system_textures.build_vram(system_textures.members(exe, 'usa'))
    base = args.hud.read_bytes()
    if base[:8] != b'T3HUD04\0' or len(base) < 12:
        raise ValueError('invalid base HUD')
    pieces, palettes = struct.unpack_from('<HH', base, 8)
    if pieces != 64 or palettes != 9 or len(base) < palettes * 32 + 12:
        raise ValueError('unexpected base HUD layout')
    split = len(base) - palettes * 32
    output = bytearray(base[:split])
    struct.pack_into('<H', output, 8, pieces + len(SPECS))
    for spec in SPECS:
        name, pixels, palette, info = extract(vram, spec)
        if len(pixels) != 192 or len(palette) != 32 or not info['visible_pixels']:
            raise ValueError(f'invalid {name} icon')
        output += struct.pack('<HHHH', 10, 16, 24, len(pixels)) + palette + pixels
    output += base[split:]
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(output)


if __name__ == '__main__':
    main()
