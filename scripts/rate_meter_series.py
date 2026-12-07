#!/usr/bin/env python3
"""Per-second readings of the fight's frame-rate meter (main.c g_meter.view) on Ymir.

The meter writes its view once a second; the probe's --watch-write keeps the first 64 writes to one
word, so each value runs in its own probe (in parallel) and the table covers 64 seconds from --from.

    scripts/rate_meter_series.py --pad PADSCRIPT --from 8000 --frames 12500 cpu end f2 f3 f4

Values: cpu, slave, end, top in 0.1 ms per image; vdp1 in 0.1 field (submit to swap); late per second;
f1..f5 pictures shown that many fields in the last second.
"""
import argparse
import json
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROBE = ROOT.parent / 'lib-saturn' / 'harness' / 'build-macos' / 'probe'
BIOS = ROOT / 'assets' / 'imported' / 'ymir' / 'profile' / 'roms' / 'ipl' / 'saturn_101a_us.bin'
# Order of main.c's VIEW_* enum; f0..f5 follow VIEW_HOLD.
VIEW = ['cpu', 'slave', 'end', 'top', 'vdp1', 'late', 'f0', 'f1', 'f2', 'f3', 'f4', 'f5']
VIEW_OFFSET = 56  # g_meter: six sums, holds[6], latency[2], then view


def symbol(elf: Path, name: str) -> int:
    for line in subprocess.run(['nm', str(elf)], capture_output=True, text=True, check=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] == name:
            return int(parts[0], 16)
    sys.exit(f'{name} not in {elf}')


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('values', nargs='+', choices=VIEW)
    p.add_argument('--disc', type=Path, default=ROOT / 'build' / 'saturn' / 'disc' / 'tekken3.bin')
    p.add_argument('--elf', type=Path, default=ROOT / 'build' / 'saturn' / 'tekken3_saturn.elf')
    p.add_argument('--pad', type=Path, required=True, help='probe --pad-script')
    p.add_argument('--from', dest='start', type=int, default=8000, help='first field watched')
    p.add_argument('--frames', type=int, default=12500)
    a = p.parse_args()

    base = symbol(a.elf, '_g_meter') + VIEW_OFFSET
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        boot = work / '0.BIN'
        subprocess.run([sys.executable, '-B', str(ROOT / 'scripts' / 'disc_file.py'), str(a.disc), '0.BIN', str(boot)],
                       check=True)
        cue = a.disc.with_suffix('.cue')

        def run(name: str) -> list[tuple[int, int]]:
            out = work / f'{name}.json'
            address = base + 4 * VIEW.index(name)
            subprocess.run([str(PROBE), '--iso', str(cue), '--bin', str(boot), '--bios', str(BIOS),
                            '--frames', str(a.frames), '--pad-script', str(a.pad), '--out', str(out),
                            '--watch-write', f'0x{address:08X}:4:{a.start}'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
            hits = json.loads(out.read_text())['watch_writes']['master']['hits']
            return [(h['frame'], h['value']) for h in hits]

        with ThreadPoolExecutor(len(a.values)) as pool:
            columns = dict(zip(a.values, pool.map(run, a.values)))
    print('field', *a.values, sep='\t')
    for k in range(min(len(c) for c in columns.values())):
        print(columns[a.values[0]][k][0], *(columns[n][k][1] for n in a.values), sep='\t')
    return 0


if __name__ == '__main__':
    sys.exit(main())
