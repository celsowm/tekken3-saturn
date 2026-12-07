#!/usr/bin/env python3
"""Copy one root-directory file out of a raw (2352-byte sector) Saturn disc image.

usage: disc_file.py DISC.bin NAME OUT        e.g. disc_file.py build/saturn/disc/tekken3.bin 0.BIN /tmp/0.bin
0.BIN is the program the emulator probe needs for --bin."""
import sys


def read_file(image, name):
    with open(image, 'rb') as disc:
        def sector(n):
            disc.seek(n * 2352 + 16)
            return disc.read(2048)

        def extent(record):
            lba, size = int.from_bytes(record[2:6], 'little'), int.from_bytes(record[10:14], 'little')
            return b''.join(sector(lba + k) for k in range((size + 2047) // 2048))[:size]

        data = extent(sector(16)[156:190])
        at = 0
        while at < len(data):
            length = data[at]
            if not length:
                at = (at // 2048 + 1) * 2048
                continue
            record = data[at:at + length]
            if record[33:33 + record[32]].split(b';')[0] == name.encode():
                return extent(record)
            at += length
    raise SystemExit(f'{name}: not in the root directory of {image}')


if __name__ == '__main__':
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    with open(sys.argv[3], 'wb') as out:
        out.write(read_file(sys.argv[1], sys.argv[2]))
