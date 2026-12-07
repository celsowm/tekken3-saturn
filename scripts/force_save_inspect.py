#!/usr/bin/env python3
"""Inspect or set the Tekken Force record in a Ymir internal Backup RAM image.

The game writes a 16-byte record named T3FORCE through the BIOS. Its payload
is 'T3FS', version 1, keys (0..3), the Doctor B. flag, a reserved byte, the
big-endian high score and an FNV-1a checksum over the first 12 bytes
(src/game/force_progress.c). The BIOS container around it is left untouched,
so a set only rewrites the payload; the game's own t3_force_progress_unpack
still validates the checksum when it loads.

    scripts/force_save_inspect.py build/force-play/final/keys3.ram
    scripts/force_save_inspect.py build/force-play/final/doctor-b.ram
"""
import argparse
from pathlib import Path

MAGIC = b'T3FS'


def checksum(payload):
    h = 0x811C9DC5
    for byte in payload[:12]:
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    return h


def unpack(payload):
    if len(payload) < 16 or payload[:4] != MAGIC or payload[4] != 1:
        return None
    hiscore = int.from_bytes(payload[8:12], 'big')
    if payload[12:16] != checksum(payload).to_bytes(4, 'big'):
        return None
    if payload[5] > 3 or payload[6] > 1 or payload[7] or hiscore > 99999990:
        return None
    return {'keys': payload[5], 'doctor': payload[6], 'hiscore': hiscore}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('image', type=Path)
    p.add_argument('--set-keys', type=int, choices=range(4))
    p.add_argument('--set-doctor', type=int, choices=range(2))
    a = p.parse_args()

    data = bytearray(a.image.read_bytes())
    at = data.find(MAGIC)
    if at < 0:
        raise SystemExit(f'{a.image}: no T3FORCE payload (run the game once to create it)')
    record = unpack(data[at:at + 16])
    print(f'{a.image}: payload at {at}, {record}')
    if a.set_keys is None and a.set_doctor is None:
        return
    payload = bytearray(data[at:at + 16])
    if a.set_keys is not None:
        payload[5] = a.set_keys
    if a.set_doctor is not None:
        payload[6] = a.set_doctor
    payload[12:16] = checksum(payload).to_bytes(4, 'big')
    data[at:at + 16] = payload
    a.image.write_bytes(data)
    print(f'{a.image}: now {unpack(payload)}')


if __name__ == '__main__':
    main()
