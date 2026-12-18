#!/usr/bin/env python3
"""Enter an Arcade or two-controller VS fight on the built disc in Ymir."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def vs_timeline():
    events = [(0, 1, 'NONE'), (0, 2, 'NONE')]
    for frame, port, button in ((1700, 1, 'START'), (1760, 1, 'START'),
                                (2250, 1, 'START'), (2330, 1, 'DOWN'),
                                (2380, 1, 'START'), (3400, 1, 'A'), (3500, 2, 'A')):
        events.extend(((frame, port, button), (frame + 6, port, 'NONE')))
    return ''.join(f'{frame} {port} buttons={buttons}\n' for frame, port, buttons in sorted(events))


def arcade_timeline():
    events = [(0, 1, 'NONE')]
    for frame, button in ((1700, 'START'), (1760, 'START'), (2250, 'START'),
                          (2380, 'START'), (3400, 'A')):
        events.extend(((frame, 1, button), (frame + 6, 1, 'NONE')))
    return ''.join(f'{frame} {port} buttons={buttons}\n' for frame, port, buttons in sorted(events))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    parser.add_argument('--disc', type=Path, help='disc to test (default: the build\'s mixed-mode tekken3.cue)')
    parser.add_argument('--probe', type=Path, default=ROOT.parent / 'lib-saturn/harness/build-macos/probe')
    parser.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--mode', choices=('arcade', 'vs'), default='vs')
    parser.add_argument('--frames', type=int, default=7000)
    parser.add_argument('--shots', type=int, nargs='*', default=[4000, 6500])
    parser.add_argument('--probe-arg', action='append', default=[], help='extra probe argument, repeatable (--probe-arg=--layers --probe-arg=0x01)')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    script = args.out / f'{args.mode}.devices'
    script.write_text(vs_timeline() if args.mode == 'vs' else arcade_timeline())
    disc = args.disc or args.build / 'disc/tekken3.cue'
    cmd = [str(args.probe), '--iso', str(disc),
           '--bin', str(args.build / 'tekken3_saturn.app.bin'), '--bios', str(args.bios),
           '--frames', str(args.frames), '--out', str(args.out / 'run.json'),
           '--port-device', '1:pad', '--port-device', '2:pad' if args.mode == 'vs' else '2:none',
           '--device-script', str(script)]
    cmd += args.probe_arg
    for frame in args.shots:
        if frame < args.frames:
            cmd += ['--screenshot', f'{frame}:{args.out / f"{frame}.png"}']
    with (args.out / 'probe.log').open('w') as log:
        subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True)
    print(args.out)


if __name__ == '__main__':
    main()
