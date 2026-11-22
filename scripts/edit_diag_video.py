#!/usr/bin/env python3
"""Cut a recording of the hardware diagnostic disc (docs/HW_DIAGNOSTIC_DISC.md) into a short captioned video.

The take is one Mednafen -qtrecord run of the disc: the system page, the CD read test, both movies and their
reports. Each cut gets a caption bar (Japanese over English by default); the CD test is sped up. The video opens
on a title card and ends on the links card of scripts/edit_arcade_video.py.

    scripts/edit_diag_video.py run.mov --out diag.mp4 --cut 14.5:21:CAPTION ... [--speed-cut 21:104:12:CAPTION]
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from edit_arcade_video import LINKS, W, H

FONT = '/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc'


def text_image(path, lines, size, tint=(255, 255, 255), bar=False):
    """A full card, or with `bar` a transparent frame with the lines on a dark band at the bottom."""
    font = ImageFont.truetype(FONT, size)
    step = size + size // 2
    image = Image.new('RGBA' if bar else 'RGB', (W, H), (0, 0, 0, 0) if bar else (0, 0, 0))
    draw = ImageDraw.Draw(image)
    y = H - len(lines) * step - 24 if bar else (H - len(lines) * step) // 2
    if bar:
        draw.rectangle((0, y - 14, W, H), fill=(0, 0, 0, 200))
    for line in lines:
        width = draw.textlength(line, font=font)
        draw.text(((W - width) / 2, y), line, font=font, fill=tint)
        y += step
    image.save(path)


def encode(inputs, out, video_filter, audio=True):
    args = ['ffmpeg', '-y', '-loglevel', 'error', *inputs]
    if not audio:
        args += ['-f', 'lavfi', '-i', 'anullsrc=r=44100:cl=stereo', '-shortest']
    args += ['-filter_complex', video_filter, '-map', '[v]', '-map', '0:a' if audio else f'{inputs.count("-i")}:a',
             '-c:v', 'libx264', '-crf', '20', '-preset', 'medium', '-pix_fmt', 'yuv420p',
             '-c:a', 'aac', '-b:a', '160k', '-ar', '44100', '-ac', '2', str(out)]
    subprocess.run(args, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('take', type=Path)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--title', action='append', default=[], help='a title card line (repeatable)')
    p.add_argument('--cut', action='append', default=[], metavar='START:END[:SPEED]:CAPTION',
                   help='a cut in take seconds; SPEED > 1 speeds it up without sound; CAPTION lines split by |')
    args = p.parse_args()
    scale = f'scale={W}:{H}:flags=lanczos,setsar=1,fps=60'
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        parts = []
        if args.title:
            png, part = work / 'title.png', work / 'title.mp4'
            text_image(png, args.title, 40)
            encode(['-loop', '1', '-t', '5', '-i', str(png)], part, f'[0:v]{scale}[v]', audio=False)
            parts.append(part)
        for n, spec in enumerate(args.cut):
            start, end, rest = spec.split(':', 2)
            start, end, speed, caption = float(start), float(end), 1.0, rest
            head, _, tail = rest.partition(':')
            if head.replace('.', '', 1).isdigit():   # the caption itself may hold colons
                speed, caption = float(head), tail
            png, part = work / f'cap{n}.png', work / f'cut{n:02d}.mp4'
            text_image(png, caption.split('|'), 28, bar=True)
            timing = f',setpts=PTS/{speed}' if speed > 1 else ''
            encode(['-ss', str(start), '-to', str(end), '-i', str(args.take), '-i', str(png)], part,
                   f'[0:v]{scale}{timing}[base];[base][1:v]overlay=0:0[v]', audio=speed <= 1)
            parts.append(part)
        png, part = work / 'links.png', work / 'links.mp4'
        text_image(png, LINKS, 30)
        encode(['-loop', '1', '-t', '7', '-i', str(png)], part, f'[0:v]{scale}[v]', audio=False)
        parts.append(part)
        listing = work / 'parts.txt'
        listing.write_text(''.join(f"file '{q}'\n" for q in parts))
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', str(listing),
                        '-c', 'copy', '-movflags', '+faststart', str(args.out)], check=True)
    print('wrote', args.out)


if __name__ == '__main__':
    main()
