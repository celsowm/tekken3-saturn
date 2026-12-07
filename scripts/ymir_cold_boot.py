#!/usr/bin/env python3
"""Cold-boot a built disc on Ymir through the real BIOS, with a Backup RAM image kept across runs.

No program is injected: the BIOS starts from power-on, reads the disc and boots it (--boot-mode bios). The internal
Backup RAM lives in --backup-ram; Ymir formats a missing image, so the first boot of a fresh image is a console with
its battery reset and shows the BIOS's language and clock screens. --setup taps through them (English, then START
until the disc boots). A second run with the same image is the next power-on of the same console: what the game
saved is still there.

Input lines (--tap FIELD:BUTTON, --hold FIELD:BUTTON:FIELDS) are pad 1 presses counted from power-on. Screenshots
(--shot FIELD, --every N from --shots-from) go to --out with the log; nothing is recorded as video. This checks an
emulator's BIOS boot, never real-hardware timing.

    scripts/ymir_cold_boot.py --build build/saturn --libsaturn ~/dev/lib-saturn --out build/coldboot-a \\
        --backup-ram build/coldboot-a/backup.bin --setup --frames 3000 --every 200
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# The battery-reset BIOS: the language screen takes input from about field 300, the clock screen after it.
# Language: RIGHT to English, A, A on Exit. Clock (from about field 600): five RIGHTs past its fields to Exit, A.
SETUP = ([(300, 'RIGHT'), (360, 'A'), (420, 'A')] + [(600 + 30 * i, 'RIGHT') for i in range(5)] +
         [(780, 'A')])


def device_lines(taps, holds):
    lines = ['0 1 buttons=NONE', '0 2 buttons=NONE']
    for field, button in taps:
        lines += [f'{field} 1 buttons={button}', f'{field + 6} 1 buttons=NONE']
    for field, button, length in holds:
        lines += [f'{field} 1 buttons={button}', f'{field + length} 1 buttons=NONE']
    return sorted(lines, key=lambda line: int(line.split()[0]))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--disc', type=Path, help='default: <build>/disc/tekken3.cue')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--libsaturn', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--backup-ram', type=Path, required=True)
    p.add_argument('--setup', action='store_true', help="tap through the battery-reset BIOS's language and clock")
    p.add_argument('--frames', type=int, default=3000)
    p.add_argument('--tap', action='append', default=[], help='FIELD:BUTTON')
    p.add_argument('--hold', action='append', default=[], help='FIELD:BUTTON:FIELDS')
    p.add_argument('--name', help="symbols typed on the ranking's name entry (ranking_entry_check.py's taps)")
    p.add_argument('--type-at', type=int, help='field of the first tap of --name')
    p.add_argument('--shot', action='append', type=int, default=[])
    p.add_argument('--every', type=int, help='fields between screenshots')
    p.add_argument('--shots-from', type=int, default=0)
    p.add_argument('--timeout', type=int, default=3600)
    a = p.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    taps = (SETUP if a.setup else []) + [(int(f), b) for f, b in (t.split(':') for t in a.tap)]
    holds = [(int(f), b, int(n)) for f, b, n in (h.split(':') for h in a.hold)]
    script = a.out / 'boot.devices'
    lines = device_lines(taps, holds)
    if a.name:
        sys.path.insert(0, str(ROOT / 'scripts'))
        from ranking_entry_check import typing  # noqa: E402
        lines = sorted(lines + typing(a.name, a.type_at)[0], key=lambda line: int(line.split()[0]))
    script.write_text('\n'.join(lines) + '\n')
    shots = set(a.shot)
    if a.every:
        shots |= set(range(a.shots_from, a.frames, a.every))
    command = [str(a.libsaturn / 'harness/build-macos/probe'), '--iso', str(a.disc or a.build / 'disc/tekken3.cue'),
               '--bios', str(a.bios), '--boot-mode', 'bios', '--frames', str(a.frames),
               '--backup-ram', str(a.backup_ram), '--out', str(a.out / 'ymir.json'),
               '--port-device', '1:pad', '--port-device', '2:none', '--device-script', str(script)]
    for field in sorted(shots):
        if 0 <= field < a.frames:
            command += ['--screenshot', f'{field}:{a.out / f"frame-{field}.png"}']
    with (a.out / 'probe.log').open('w') as log:
        result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, timeout=a.timeout)
    print(f'probe exit {result.returncode}; {len(shots)} screenshots in {a.out}')
    sys.exit(result.returncode)


if __name__ == '__main__':
    main()
