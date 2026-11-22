#!/usr/bin/env python3
"""Write DIAGSUM.BIN: the expected CRCs of chosen disc files, for the hardware diagnostic disc.

The diagnostic (src/saturn/hw_diag.c, T3_HW_DIAGNOSTICS) reads the same files from the CD with several
read strategies and compares every sector with this table, so a console can tell whether CD data arrives
intact, and if not, how it is damaged. It also shows each movie's expected packet signature next to the
one the player measured. Big-endian layout:

    'T3DSUM01'  u32 file_count  u32 sector_count  u32 movie_count
    file_count x { char name[16]  u32 size  u32 crc32  u32 first_sector  u32 sectors }
    sector_count x { u32 crc32  u16 repeated_words  u16 0 }
    movie_count x { char name[16]  u32 packets  u32 hash }   (check_movie_signature.py)
    u32 crc32 of everything above

A sector's CRC covers only the file's bytes (the last sector may be short). repeated_words counts the
16-bit words equal to the word before them, the signature of a data port read that did not advance.
"""
import argparse
import struct
import zlib
from pathlib import Path

from check_movie_signature import signature

SECTOR = 2048


def repeated_words(chunk):
    words = struct.unpack(f'>{len(chunk) // 2}H', chunk[:len(chunk) // 2 * 2])
    return sum(1 for a, b in zip(words, words[1:]) if a == b)


def disc_name(path):
    name = path.name.upper()
    if len(name) > 15:
        raise SystemExit(f'{name}: name longer than 15 characters')
    return name.encode('ascii').ljust(16, b'\0')


def build(paths, movies):
    entries, sectors = [], []
    for path in paths:
        data = path.read_bytes()
        first = len(sectors)
        for offset in range(0, len(data), SECTOR):
            chunk = data[offset:offset + SECTOR]
            sectors.append((zlib.crc32(chunk), repeated_words(chunk)))
        entries.append((path, len(data), zlib.crc32(data), first, len(sectors) - first))
    signatures = [(path, *signature(path)) for path in movies]
    out = bytearray(b'T3DSUM01' + struct.pack('>III', len(entries), len(sectors), len(signatures)))
    for path, size, crc, first, count in entries:
        out += disc_name(path) + struct.pack('>IIII', size, crc, first, count)
    for crc, repeats in sectors:
        out += struct.pack('>IHH', crc, min(repeats, 0xFFFF), 0)
    for path, packets, digest in signatures:
        out += disc_name(path) + struct.pack('>II', packets, digest)
    out += struct.pack('>I', zlib.crc32(out))
    return bytes(out), entries, signatures


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--movie', type=Path, action='append', default=[], help='a SATMOV01 movie on the disc')
    parser.add_argument('files', type=Path, nargs='+')
    args = parser.parse_args()
    data, entries, signatures = build(args.files, args.movie)
    args.out.write_bytes(data)
    for path, size, crc, first, count in entries:
        print(f'{path.name:<12} {size:>9} bytes  {count:>5} sectors  crc {crc:08X}')
    for path, packets, digest in signatures:
        print(f'{path.name:<12} PACKETS={packets} HASH={digest}')


if __name__ == '__main__':
    main()
