#!/usr/bin/env python3
"""Record one scripted arcade fight on Ymir once per VDP layer set, for the RC2 X-ray clip.

The probe's --layers MASK (bit 0 VDP1 sprites, 1 RBG0, 2 NBG0, 3 NBG1, 4 NBG2, 5 NBG3) switches layers off without
touching the simulation, so every take shows the same fields. The pad script is scripts/record_ymir_video.py's
generated route (the player walks in and attacks). The `full` take also records the sound (audio.s16, stereo 44100)
and spans --full-from..--full-to; the layer takes span --from..--to. One folder per take under --out, a PNG every
--step fields.

    scripts/xray_takes.py --out build/rc2x
"""
import argparse
import subprocess
from pathlib import Path
from types import SimpleNamespace

from record_ymir_video import route

ROOT = Path(__file__).resolve().parents[1]
PROBE = ROOT.parent / 'lib-saturn/harness/build-macos/probe'
BIOS = ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin'
LAYER_TAKES = {'vdp1': 0x01, 'vdp2': 0x3E, 'rbg0': 0x02, 'nbg0': 0x04}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    parser.add_argument('--from', dest='start', type=int, default=6400)
    parser.add_argument('--to', type=int, default=7400)
    parser.add_argument('--full-from', type=int, default=6000)
    parser.add_argument('--full-to', type=int, default=8400)
    parser.add_argument('--step', type=int, default=2)
    parser.add_argument('--seed', type=int, default=3)
    args = parser.parse_args()
    frames = args.full_to + 10
    pad = args.out / 'route.pad'
    args.out.mkdir(parents=True, exist_ok=True)
    text = route(SimpleNamespace(skip_at=1700, title_at=2250, down=0, right=0, pick_at=3400,
                                 fight_from=6300, seed=args.seed, frames=frames))
    # The same presses as scripts/ymir_frontend_smoke.py's arcade run (START at 2380, A at 3400): that route reaches
    # the temple stage, whose stone floor shows what RBG0 draws.
    for old, new in (('2330 START', '2380 START'), ('2336 NONE', '2386 NONE'), ('3400 START', '3400 A')):
        assert old in text, old
        text = text.replace(old, new)
    pad.write_text(text)
    takes = {'full': (0x3F, args.full_from, args.full_to)}
    takes.update({name: (mask, args.start, args.to) for name, mask in LAYER_TAKES.items()})
    jobs = []
    for name, (mask, first, last) in takes.items():
        folder = args.out / name
        folder.mkdir(exist_ok=True)
        cmd = [str(PROBE), '--iso', str(args.build / 'disc/tekken3.cue'),
               '--bin', str(args.build / 'tekken3_saturn.app.bin'), '--bios', str(BIOS),
               '--frames', str(frames), '--out', str(folder / 'run.json'), '--pad-script', str(pad),
               '--layers', hex(mask)]
        if name == 'full':
            cmd += ['--dump-audio', str(folder / 'audio.s16')]
        for field in range(first, last + 1, args.step):
            cmd += ['--screenshot', f'{field}:{folder / f"{field:06}.png"}']
        log = (folder / 'probe.log').open('w')
        jobs.append(subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=log))
    for job in jobs:
        job.wait()


if __name__ == '__main__':
    main()
