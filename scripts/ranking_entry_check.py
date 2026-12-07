#!/usr/bin/env python3
"""Type a name on the ranking's name entry on Ymir and keep screenshots.

Use a build configured with -DT3_RANKING_PROBE=<wins>: the title opens a Survival result with that many wins for the
first character, then the ranking's name entry. This script skips the intro, leaves the result with START at
--result-start, then types --name from --type-at (RIGHT or LEFT taps to each symbol, then A). The cursor starts on A.
Screenshots, the observation JSON and logs stay; nothing else is recorded. A second boot (--frames past the entry)
shows the saved name and, for GON, Gon's select cell. This checks injected execution in an emulator, never
real-hardware timing.
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from hw_report_check import SKIP_INTRO  # noqa: E402

ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789<=. '
TAP = 8   # fields per tap: 2 held, 6 released, so the entry's hold repeat never starts


def typing(name, at):
    """Device lines that move the cursor to each symbol in `name` (the shorter way round) and press A."""
    lines, cursor = [], 0
    for symbol in name:
        target = ALPHABET.index(symbol)
        right = (target - cursor) % len(ALPHABET)
        steps, button = (right, 'RIGHT') if right <= len(ALPHABET) - right else (len(ALPHABET) - right, 'LEFT')
        for _ in range(steps):
            lines += [f'{at} 1 buttons={button}', f'{at + 2} 1 buttons=NONE']
            at += TAP
        lines += [f'{at} 1 buttons=A', f'{at + 2} 1 buttons=NONE']
        at += TAP
        cursor = target
    return lines, at


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--libsaturn', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--frames', type=int, default=2400)
    p.add_argument('--every', type=int, default=100, help='fields between screenshots')
    p.add_argument('--shots-from', type=int, default=300)
    p.add_argument('--timeout', type=int, default=1200)
    p.add_argument('--result-start', type=int, default=900, help='field of the START that leaves the result')
    p.add_argument('--type-at', type=int, default=1200, help='field of the first tap on the name entry')
    p.add_argument('--name', default='GON', help='symbols to type; empty for none')
    p.add_argument('--backup-ram', type=Path,
                   help='internal Backup RAM image kept across runs: a second run with the same image sees the saves')
    p.add_argument('--dump-range', action='append', default=[],
                   help='ADDRESS:BYTES of guest memory read at the last field (saturn_probe --dump-range)')
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    lines = ['0 1 buttons=NONE', '0 2 buttons=NONE']
    for at, button in SKIP_INTRO + [(args.result_start, 'START')]:
        lines += [f'{at} 1 buttons={button}', f'{at + 6} 1 buttons=NONE']
    typed, end = typing(args.name, args.type_at)
    lines += typed
    print(f'typing ends at field {end}')
    script = args.out / 'entry.devices'
    script.write_text('\n'.join(sorted(lines, key=lambda line: int(line.split()[0]))) + '\n')
    shots = []
    for field in range(args.shots_from, args.frames - 1, args.every):
        shots += ['--screenshot-frame', str(field)]
    command = [sys.executable, str(ROOT / 'scripts/saturn_probe.py'), '--build', str(args.build),
               '--disc', str(args.build / 'disc/tekken3.cue'), '--bios', str(args.bios),
               '--libsaturn', str(args.libsaturn), '--out', str(args.out / 'run'),
               '--frames', str(args.frames), '--timeout', str(args.timeout),
               '--port2', 'none', '--device-script', str(script)] + shots
    if args.backup_ram:
        command += ['--backup-ram', str(args.backup_ram)]
    for spec in args.dump_range:
        command += ['--dump-range', spec]
    sys.exit(subprocess.run(command).returncode)


if __name__ == '__main__':
    main()
