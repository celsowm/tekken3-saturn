#!/usr/bin/env python3
"""Report which private alternate fighter packs fit the Team Battle buffers.

Reads the generated roster limits and Force boss-pack manifest. No retail data
is written; regenerate the inputs by building the configured Saturn target.
"""
import argparse
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    args = parser.parse_args()
    generated = args.build / 'generated'
    header = (generated / 'fighters/t3_roster.h').read_text()
    rows = json.loads((generated / 'force-boss/boss-packs.json').read_text())['alternate']
    names = ('VERTICES', 'PROJECTED_VERTICES', 'FACES', 'TEXTURES',
             'ARCHIVE_BYTES', 'LIGHT_NORMALS', 'STORE_BYTES', 'ARENA_BYTES')
    limits = {}
    for name in names:
        match = re.search(rf'^#define T3_ROSTER_{name} (\d+)u', header, re.MULTILINE)
        if not match:
            raise SystemExit(f'missing T3_ROSTER_{name} in generated roster header')
        limits[name] = int(match.group(1))
    team_header = generated / 'force-boss/t3_team_costume_limits.h'
    if team_header.is_file():
        overrides = team_header.read_text()
        for name in names:
            match = re.search(rf'^#define T3_ROSTER_{name} (\d+)u', overrides, re.MULTILINE)
            if match:
                limits[name] = int(match.group(1))
    fields = {'vertices': 'VERTICES', 'projected_vertices': 'PROJECTED_VERTICES',
              'faces': 'FACES', 'textures': 'TEXTURES', 'archive_bytes': 'ARCHIVE_BYTES',
              'light_normals': 'LIGHT_NORMALS'}
    fit = 0
    for row in rows:
        failures = [f'{field} {row[field]} > {limits[limit]}' for field, limit in fields.items()
                    if row[field] > limits[limit]]
        # The lit fight drops 12 bytes of bind vertices per vertex from the
        # compact mesh; the pack loader also requires 16 bytes of padding.
        store = row['hot_bytes'] + row['compact_bytes'] - 12 * row['vertices'] + 16
        if store > limits['STORE_BYTES']:
            failures.append(f'store {store} > {limits["STORE_BYTES"]}')
        if not failures:
            fit += 1
        print(f'{row["name"]} costume {row["costume"]}: ' + ('; '.join(failures) if failures else 'fits'))
    print(f'{fit}/{len(rows)} alternate packs fit the lit roster limits')
    # Check the actual bank and camera sections of every default and
    # alternate pack, including cases in which both actors share one bank.
    archive = (generated / 'force-boss/BOSSPAK.BIN').read_bytes()
    if archive[:8] != b'T3BP0001':
        raise SystemExit('invalid boss pack archive')
    entries = struct.unpack_from('>I', archive, 8)[0]
    packed = {}
    for i in range(entries):
        character, costume, offset, length = struct.unpack_from('>4I', archive, 12 + i * 16)
        if offset + length > len(archive) or length < 256:
            raise SystemExit('invalid boss pack directory')
        packed[character, costume] = archive[offset:offset + 256]
    fighters = generated / 'fighters'
    for path in sorted(fighters.glob('F[0-9][0-9].BIN')):
        character = int(path.stem[1:])
        if character < 21:
            with path.open('rb') as source:
                packed[character, 0] = source.read(256)
    headers = {}
    for key, data in packed.items():
        if len(data) != 256:
            raise SystemExit(f'truncated fighter pack {key}')
        words = struct.unpack('>64I', data)
        if words[0] != 0x54334650 or words[2] != key[0]:
            raise SystemExit(f'invalid fighter pack {key}')
        headers[key] = (words[3], words[20], words[31], words[33])
    align = lambda value: (value + 15) & ~15
    worst = (0, None, None)
    mismatches = []
    for a, (kind_a, hash_a, bank_a, camera_a) in headers.items():
        for b, (kind_b, hash_b, bank_b, camera_b) in headers.items():
            shared = kind_a == kind_b
            if shared and (hash_a != hash_b or bank_a != bank_b):
                mismatches.append((a, b))
            used = align(bank_a) + (0 if shared else align(bank_b)) + align(camera_a) + align(camera_b)
            if used > worst[0]:
                worst = (used, a, b)
    print(f'{len(headers)**2} ordered pack pairings: worst arena {worst[0]}/{limits["ARENA_BYTES"]} bytes '
          f'({worst[1]} vs {worst[2]}); incompatible shared banks: {len(mismatches)}')
    if fit != len(rows) or worst[0] > limits['ARENA_BYTES'] or mismatches:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
