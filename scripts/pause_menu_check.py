#!/usr/bin/env python3
"""Drive the fight's pause menu on Ymir: START opens it, the cursor goes to COMMAND, the list opens and
closes, the cursor goes to RESET and leaves the fight.

Port 1 pauses. Port 2 is idle, so the CPU fights and the fight stands still while the menu is open. The run
keeps a screenshot at each step and the observation JSON; read the pictures, then delete the run folder's
video if one was made. Checks the emulator's injected execution only, never real-hardware timing.

The run ends on the title: RESET leaves the fight (restart_program(PHASE_MENU)), and the probe then cannot
decode the fight's diagnostics block ("unsupported diagnostics magic/version"). That exit code 1 is expected;
the screenshots are the result.

    scripts/pause_menu_check.py --build build/saturn --libsaturn ~/dev/lib-saturn --out build/pause-check
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from hw_report_check import INTRO, SKIP_INTRO, device_script  # noqa: E402

# Title START, ARCADE MODE, then the pick on the select screen (as arcade_ladder_check.py's TO_LADDER).
TO_FIGHT = SKIP_INTRO + [(INTRO + 400, 'START'), (INTRO + 480, 'START'),
                         (INTRO + 2100, 'START'), (INTRO + 2160, 'START')]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--libsaturn', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--pause', type=int, default=INTRO + 2900, help='field of port 1 START inside the fight')
    p.add_argument('--frames', type=int, default=None)
    p.add_argument('--timeout', type=int, default=1500)
    args = p.parse_args()
    p_at = args.pause
    frames = args.frames or p_at + 900
    args.out.mkdir(parents=True, exist_ok=True)
    script = args.out / 'pause.devices'
    # Open, then COMMAND (DOWN, A), the list closes on A, then RESET (one DOWN from COMMAND, then A).
    steps = [(p_at, 'START'), (p_at + 120, 'DOWN'), (p_at + 180, 'A'),
             (p_at + 320, 'A'), (p_at + 420, 'DOWN'), (p_at + 540, 'A')]
    lines = device_script(TO_FIGHT + steps)
    script.write_text(lines)
    shots = []
    for field in (p_at - 30, p_at + 60, p_at + 110, p_at + 250, p_at + 380, p_at + 520, p_at + 600, p_at + 800):
        if field < frames:
            shots += ['--screenshot-frame', str(field)]
    command = [sys.executable, str(ROOT / 'scripts/saturn_probe.py'), '--build', str(args.build),
               '--bios', str(args.bios), '--libsaturn', str(args.libsaturn), '--out', str(args.out / 'run'),
               '--frames', str(frames), '--timeout', str(args.timeout), '--port2', 'none',
               '--device-script', str(script)] + shots
    sys.exit(subprocess.run(command).returncode)


if __name__ == '__main__':
    main()
