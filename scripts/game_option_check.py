#!/usr/bin/env python3
"""Drive GAME OPTION on Ymir: the title, OPTION MODE, GAME OPTION, ROUND TIME set to 50 SECONDS, back out, then a
fight on the select screen. The fight's round timer should start at 50, not 40: the screenshot of the fight shows it.

Port 2 is idle, so the CPU fights. Screenshots at each step go to the run folder with the observation JSON; read
the pictures. Checks the emulator's injected execution only, never real-hardware timing.

    scripts/game_option_check.py --build build/saturn --libsaturn ~/dev/lib-saturn --out build/game-option-check
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from hw_report_check import INTRO, SKIP_INTRO, TO_OPTIONS, device_script  # noqa: E402

# OPTION MODE is open (TO_OPTIONS). GAME OPTION: START opens it, DOWN twice reaches ROUND TIME, RIGHT makes it 50.
GAME_OPTION = [(INTRO + 560, 'START'), (INTRO + 640, 'DOWN'), (INTRO + 700, 'DOWN'), (INTRO + 760, 'RIGHT')]
# B leaves GAME OPTION (saved), B leaves OPTION MODE; DOWN from OPTION wraps to ARCADE; START; the two picks.
BACK_AND_FIGHT = [(INTRO + 900, 'B'), (INTRO + 960, 'B'), (INTRO + 1010, 'DOWN'), (INTRO + 1040, 'START'),
                  (INTRO + 2100, 'START'), (INTRO + 2160, 'START'), (INTRO + 2400, 'START')]
SHOTS = [INTRO + 600, INTRO + 820, INTRO + 1000, INTRO + 4700, INTRO + 5200]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--libsaturn', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--frames', type=int, default=INTRO + 5500)
    p.add_argument('--timeout', type=int, default=1500)
    p.add_argument('--backup-ram', type=Path, help='a Backup RAM image shared by runs (the saved options carry over)')
    p.add_argument('--reopen', action='store_true',
                   help='only open GAME OPTION and take its picture: the values an earlier run saved '
                        '(exit 1 is expected: the run never reaches a fight)')
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    script = args.out / 'game_option.devices'
    if args.reopen:
        script.write_text(device_script(SKIP_INTRO + TO_OPTIONS + GAME_OPTION[:1]))
        frames, shots = INTRO + 800, [INTRO + 600]
    else:
        script.write_text(device_script(SKIP_INTRO + TO_OPTIONS + GAME_OPTION + BACK_AND_FIGHT))
        frames, shots = args.frames, SHOTS
    picture = []
    for field in shots:
        if field < frames:
            picture += ['--screenshot-frame', str(field)]
    command = [sys.executable, str(ROOT / 'scripts/saturn_probe.py'), '--build', str(args.build),
               '--bios', str(args.bios), '--libsaturn', str(args.libsaturn), '--out', str(args.out / 'run'),
               '--frames', str(frames), '--timeout', str(args.timeout), '--port2', 'none',
               '--device-script', str(script)] + picture
    if args.backup_ram:
        command += ['--backup-ram', str(args.backup_ram)]
    sys.exit(subprocess.run(command).returncode)


if __name__ == '__main__':
    main()
