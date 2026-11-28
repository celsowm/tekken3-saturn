#!/usr/bin/env python3
"""Build a shared indexed palette and private team portraits for 8-bit VDP1."""
from pathlib import Path
import struct
import sys
from PIL import Image

source, destination = map(Path, sys.argv[1:])
data = source.read_bytes()
if data[:8] != b'T3FC0001':
    raise ValueError('invalid FACES.BIN')
count, width, height = struct.unpack_from('>HHH', data, 8)
if (count, width, height) != (20, 31, 54):
    raise ValueError('unexpected face dimensions')
# All portraits share one palette: a high-resolution Saturn menu uses an
# 8-bit VDP1 framebuffer, so LUT4 sprites cannot emit RGB555 there.
montage = Image.new('RGB', (width * count, height))
at = 14
for face in range(count):
    palette = struct.unpack_from('>63H', data, at)
    at += 126
    indices = data[at:at + width * height]
    at += width * height
    image = Image.new('RGB', (width, height))
    image.putdata([((palette[i-1] & 31) * 255 // 31,
                    ((palette[i-1] >> 5) & 31) * 255 // 31,
                    ((palette[i-1] >> 10) & 31) * 255 // 31) for i in indices])
    montage.paste(image, (face * width, 0))
if at != len(data):
    raise ValueError('trailing face data')
quantised = montage.quantize(colors=63, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
colors = quantised.getpalette()
out = bytearray(b'T3TF0002')
for i in range(63):
    out += struct.pack('>H', 0x8000 | (colors[i*3] >> 3) | ((colors[i*3+1] >> 3) << 5) |
                       ((colors[i*3+2] >> 3) << 10))
for face in range(count):
    for y in range(height):
        out += bytes(v + 8 for v in quantised.crop((face*width, y, (face+1)*width, y+1)).getdata())
        out.append(0)  # VDP1 texture width must be a multiple of eight.
destination.write_bytes(out)
