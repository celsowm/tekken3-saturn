#!/usr/bin/env python3
"""Screenshots of a disc build on the headless Ymir probe at chosen program fields, as one contact sheet.

Boot the disc straight into a fight with -DT3_BOOT_FIGHTERS="P1;P2" -DT3_TEST_SKIP_INTRO=ON; the attract fight then plays
by itself. Full-size frames are deleted after the sheet is written (they are the disk cost).

    scripts/ymir_shots.py --build build/saturn --out build/shots --fields 1700:2500:30 [--crop X Y W H] [--scale 2]
"""
import argparse
import subprocess
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    p.add_argument('--probe', type=Path, default=ROOT.parent / 'lib-saturn/harness/build-macos/probe')
    p.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--fields', required=True, help='first:last:step')
    p.add_argument('--crop', type=int, nargs=4, metavar=('X', 'Y', 'W', 'H'), help='crop each frame before the sheet')
    p.add_argument('--scale', type=float, default=0.5)
    p.add_argument('--columns', type=int, default=6)
    args = p.parse_args()
    first, last, step = map(int, args.fields.split(':'))
    shots = list(range(first, last + 1, step))
    args.out.mkdir(parents=True, exist_ok=True)
    command = [str(args.probe), '--iso', str(args.build / 'disc/tekken3.cue'), '--bin', str(args.build / 'tekken3_saturn.app.bin'),
               '--bios', str(args.bios), '--frames', str(last + 10), '--out', str(args.out / 'run.json')]
    for field in shots:
        command += ['--screenshot', f'{field}:{args.out / f"{field}.png"}']
    subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    images = []
    for field in shots:
        path = args.out / f'{field}.png'
        if not path.exists():
            continue
        image = Image.open(path).convert('RGB')
        if args.crop:
            x, y, w, h = args.crop
            image = image.crop((x, y, x + w, y + h))
        images.append(image.resize((int(image.width * args.scale), int(image.height * args.scale))))
        path.unlink()
    if not images:
        raise SystemExit('no screenshots were written')
    w, h = images[0].size
    rows = (len(images) + args.columns - 1) // args.columns
    sheet = Image.new('RGB', (w * args.columns, h * rows))
    for n, image in enumerate(images):
        sheet.paste(image, ((n % args.columns) * w, (n // args.columns) * h))
    sheet.save(args.out / 'sheet.png')
    print(args.out / 'sheet.png', len(images), 'frames')


if __name__ == '__main__':
    main()
