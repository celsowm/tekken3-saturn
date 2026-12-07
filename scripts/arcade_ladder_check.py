#!/usr/bin/env python3
"""Run a one-player arcade ladder on Ymir and keep a screenshot every few seconds.

Use a build configured with -DT3_LADDER_SELFTEST=ON: each fight is won on its
own after 240 fields and fight 10 hands over to True Ogre, so one run covers
the ten VS screens (STAGE 1 .. 10), True Ogre and the closing screen. On an
ordinary build the pad stays idle after the pick, so the CPU wins and the run
shows CONTINUE? and GAME OVER. --challenger FIELD presses START on port 2 at
that field (A NEW CHALLENGER), then both players pick. Screenshots, the observation JSON
and logs stay; nothing else is recorded. This checks injected execution in an
emulator, never real-hardware timing.
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from hw_report_check import INTRO, SKIP_INTRO, device_script  # noqa: E402

# Title START, ARCADE MODE (the first row), then the pick on the select screen.
TO_LADDER = SKIP_INTRO + [(INTRO + 400, 'START'), (INTRO + 480, 'START'),
                          (INTRO + 2100, 'START'), (INTRO + 2160, 'START')]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build/ladder-test')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--libsaturn', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--frames', type=int, default=22000)
    p.add_argument('--every', type=int, default=400, help='fields between screenshots')
    p.add_argument('--timeout', type=int, default=3000)
    p.add_argument('--port2', choices=('pad', 'none'), default='pad',
                   help='a second pad must not turn the arcade ladder into a versus match')
    p.add_argument('--challenger', type=int, help='field of port 2 START, inside a ladder fight')
    p.add_argument('--challenger-attacks', action='store_true',
                   help='port 2 walks in and attacks through the challenge match, so it wins and carries the run on')
    p.add_argument('--continue-start', type=int,
                   help='field of port 1 START on CONTINUE?: the select screen runs again, then the same fight index')
    p.add_argument('--shots-from', type=int, help='first screenshot field (default: just after the pick)')
    p.add_argument('--select-after', type=int,
                   help='field of port 1 START that skips the ranking after the closing screen; the title, ARCADE MODE '
                        'and the select screen follow, to see which characters the clear unlocked')
    p.add_argument('--backup-ram', type=Path, help='internal Backup RAM image kept across runs')
    p.add_argument('--dump-range', action='append', default=[],
                   help='ADDRESS:BYTES of guest memory read at the last field (saturn_probe --dump-range)')
    p.add_argument('--capture-audio', action='store_true',
                   help='keep the SCSP output as run/audio.s16le (private; delete it once read)')
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    script = args.out / 'ladder.devices'
    lines = device_script(TO_LADDER)
    if args.continue_start:
        # START answers CONTINUE?; the select screen then takes the pick again (START twice, as TO_LADDER does).
        for at in (args.continue_start, args.continue_start + 1700, args.continue_start + 1760):
            lines += f'{at} 1 buttons=START\n{at + 6} 1 buttons=NONE\n'
    if args.select_after:
        for at in (args.select_after, args.select_after + 600, args.select_after + 680):
            lines += f'{at} 1 buttons=START\n{at + 6} 1 buttons=NONE\n'
    if args.challenger:
        # START on port 2, then both picks on the select screen that follows.
        for at, port in [(args.challenger, 2), (args.challenger + 1700, 1), (args.challenger + 1700, 2)]:
            lines += f'{at} {port} buttons=START\n{at + 6} {port} buttons=NONE\n'
        if args.challenger_attacks:
            for at in range(args.challenger + 2600, args.frames, 24):
                # Port 2 starts on the right: LEFT walks toward port 1, then a low kick, which an idle
                # standing guard does not stop.
                lines += f'{at} 2 buttons=LEFT\n{at + 12} 2 buttons=DOWN+A\n'
    script.write_text(''.join(sorted(lines.splitlines(True), key=lambda line: int(line.split()[0]))))
    shots = []
    for field in range(args.shots_from or INTRO + 2200, args.frames - 1, args.every):
        shots += ['--screenshot-frame', str(field)]
    command = [sys.executable, str(ROOT / 'scripts/saturn_probe.py'), '--build', str(args.build),
               '--disc', str(args.build / 'disc/tekken3.cue'), '--bios', str(args.bios),
               '--libsaturn', str(args.libsaturn), '--out', str(args.out / 'run'),
               '--frames', str(args.frames), '--timeout', str(args.timeout),
               '--port2', args.port2, '--device-script', str(script)] + shots
    for spec in args.dump_range:
        command += ['--dump-range', spec]
    if args.capture_audio:
        command.append('--capture-audio')
    if args.backup_ram:
        command += ['--backup-ram', str(args.backup_ram)]
    sys.exit(subprocess.run(command).returncode)


if __name__ == '__main__':
    main()
