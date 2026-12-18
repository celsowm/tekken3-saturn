#!/usr/bin/env python3
"""Open OPTION MODE on the headless Ymir probe and keep one screenshot of the option list and of a page.

    scripts/ymir_option_pages.py --build build/saturn --out build/opt-shots --row 3 [--right 2]
START through the opening and title, UP once (OPTION), START, DOWN `row` times, START, then RIGHT `right` times on the page."""
import argparse
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    p.add_argument('--probe', type=Path, default=ROOT.parent / 'lib-saturn/harness/build-macos/probe')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--mode-up', type=int, default=1, help='UP presses on the mode list (1 = OPTION, 2 = THEATER)')
    p.add_argument('--row', type=int, default=3)
    p.add_argument('--right', type=int, default=0)
    p.add_argument('--act', type=int, default=0, help='START presses on the page')
    p.add_argument('--shot', type=int, action='append', default=[], help='extra screenshot, in fields after the last press')
    p.add_argument('--wait', type=int, default=60, help='fields between the last press and the page shot')
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    lines = ['0 NONE']
    at = 1700
    def tap(button, gap=40):
        nonlocal at
        lines.extend([f'{at} {button}', f'{at + 6} NONE']); at += gap
    tap('START', 60); tap('START', 490); tap('START', 80); [tap('UP') for _ in range(args.mode_up)]; tap('START', 120)
    list_at = at
    for _ in range(args.row): tap('DOWN')
    if args.mode_up == 1: tap('START', 120)
    page_at = at
    for _ in range(args.right): tap('RIGHT')
    for _ in range(args.act): tap('START', 200)
    end = at + args.wait
    pad = args.out / 'o.pad'
    pad.write_text('\n'.join(lines) + '\n')
    shots = {'list': list_at - 20, 'page': end - 10}
    shots.update({f'at{n}': at + n for n in args.shot})
    command = [str(args.probe), '--iso', str(args.build / 'disc/tekken3.cue'), '--bin', str(args.build / 'tekken3_saturn.app.bin'),
               '--bios', str(args.bios), '--frames', str(end + 20), '--out', str(args.out / 'run.json'), '--pad-script', str(pad)]
    for name, field in shots.items():
        command += ['--screenshot', f'{field}:{args.out / (name + ".png")}']
    subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
    print(args.out)


if __name__ == '__main__':
    main()
