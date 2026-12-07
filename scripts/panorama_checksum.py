#!/usr/bin/env python3
"""The panorama checksums a T3_BG_DEBUG disc should show on screen.

usage: panorama_checksum.py DISC.bin
The disc's second text line is "Sss Ccccccccc Nnnnnnnnn Xnn": stage, checksum of the characters in VDP2 VRAM, checksum of the
four name pages, and how many times a checksum changed during the fight (src/saturn/stage_vdp2.c)."""
import struct
import sys

from disc_file import read_file

HEAD, FLOOR = 2048, 512 * 256
NAME_ROW, NAME_ROWS, PAGE, PAGE_ROW = 2048 // 8 * 4, 352 // 8, 0x4000, 256
NAMES_AT = HEAD + FLOOR
CHARS_AT = NAMES_AT + NAME_ROW * NAME_ROWS


def checksum(data):
    value = 0
    for (word,) in struct.iter_unpack('>H', data):
        value = (value * 31 + word) & 0xFFFFFFFF
    return value


def main(image):
    for stage in range(19):
        try:
            data = read_file(image, f'STG{stage:02d}.BIN')
        except SystemExit:
            continue
        chars = struct.unpack_from('>I', data, 7 * 4)[0]
        pages = bytearray(4 * PAGE)
        for row in range(NAME_ROWS):
            for page in range(4):
                source = NAMES_AT + row * NAME_ROW + page * PAGE_ROW
                at = page * PAGE + row * PAGE_ROW
                pages[at:at + PAGE_ROW] = data[source:source + PAGE_ROW]
        print(f'S{stage:02X} C{checksum(data[CHARS_AT:CHARS_AT + chars * 32]):08X} N{checksum(pages):08X}')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    main(sys.argv[1])
