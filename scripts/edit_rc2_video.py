#!/usr/bin/env python3
"""Cut the RC2 clip: a fight montage, a technical X-ray of the Saturn's chips, the console on video, the links.

Takes (scripts/xray_takes.py and scripts/ymir_ball_flow.py --two --keep, Ymir, one folder each):
  full   the whole fight with the sound (every field a PNG): the montage and the live picture of the X-ray
  vdp1   the same fight with only the VDP1 sprite layer on
  vdp2   only the VDP2 layers; rbg0 / nbg0: one VDP2 layer each (the floor, the backdrop)
  ball   2-player Tekken Ball with the sound
The layer takes come from the probe's --layers switch, so they show the same fields as `full`: the X-ray stacks them
as the three planes the VDP2 and VDP1 add up to, and builds the picture layer by layer. The SH-2 lanes are a drawing
(the roles are the game's; the blocks are not a measurement); the waveform is the take's own sound.
Text is English only. Fonts: Impact (titles), DIN Condensed Bold (labels), Menlo (data). The release name is read from
src/saturn/version.h; the last card carries the links of scripts/edit_arcade_video.py.

    scripts/edit_rc2_video.py --takes build/rc2x --hardware ~/Downloads/clip.mp4 --out build/rc2-clip.mp4
"""
import argparse
import math
import re
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from edit_arcade_video import LINKS
from release_version import version

CW, CH, GW, FPS, RATE = 1280, 720, 960, 30, 44100
SAMPLES = RATE // FPS
SUP = '/System/Library/Fonts/Supplemental/'
IMPACT, DIN, MENLO = SUP + 'Impact.ttf', SUP + 'DIN Condensed Bold.ttf', '/System/Library/Fonts/Menlo.ttc'
WINDOW = 6750                    # the X-ray loops fields 6750..6948: a kick, its spark, the knock-down
WINDOW_FRAMES = 100

MAGENTA, TEAL, AMBER, BLUE, GREEN = (255, 64, 150), (64, 230, 200), (255, 206, 64), (110, 150, 255), (150, 255, 110)
ORANGE, LAVENDER, GREY, RED, WHITE = (255, 150, 60), (190, 190, 255), (150, 150, 165), (255, 70, 90), (255, 255, 255)

# (take, first field, last field, caption, sub line, colour)
MONTAGE = [
    ('full', 6420, 6560, 'NO\nSLOWDOWN', 'on special moves', RED),
    ('full', 6580, 6640, 'ORIGINAL\nHIT SPARKS', 'drawn from the arcade effects', AMBER),
    ('full', 6780, 6860, 'GOURAUD\nLIGHTING', 'on every fighter', TEAL),
    ('full', 6990, 7060, 'ORIGINAL\nHIT SPARKS', 'drawn from the arcade effects', AMBER),
    ('full', 7130, 7230, 'K.O.\nAND REPLAY', 'the arcade way', MAGENTA),
]
BALL = ('ball', 5640, 5900, 'TEKKEN\nBALL', 'now for two players', GREEN)
HARDWARE_SPAN = (2.0, 8.5)

ROWS = [  # name, colour, role
    ('VDP2', TEAL, 'Backdrop on NBG0, floor on RBG0 (rotation layer)'),
    ('VDP1', MAGENTA, 'Fighters, shadows, sparks and the HUD as polygons'),
    ('SH-2 MASTER', BLUE, 'Camera, effects and the VDP1 command lists'),
    ('SH-2 SLAVE', GREEN, 'Fight simulation and poses, 60 ticks a second'),
    ('SCSP', ORANGE, 'Sound effects: 68000 and 32 voices'),
    ('CD-DA', LAVENDER, 'Soundtrack and data streamed from the disc'),
]

_fonts = {}


def font(path, size, index=0):
    key = (path, size, index)
    if key not in _fonts:
        _fonts[key] = ImageFont.truetype(path, size, index=index)
    return _fonts[key]


def ease(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def spaced(draw, x, y, text, fnt, fill, gap=4, center=False):
    width = sum(draw.textlength(c, font=fnt) for c in text) + gap * (len(text) - 1)
    x = x - width / 2 if center else x
    for c in text:
        draw.text((x, y), c, font=fnt, fill=fill)
        x += draw.textlength(c, font=fnt) + gap
    return width


def glow_text(canvas, x, y, text, fnt, fill, radius=14, center=False, stroke=0, stroke_fill=(0, 0, 0), strength=1.0):
    layer = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    anchor = 'ma' if center else 'la'
    draw.text((x, y), text, font=fnt, fill=fill + (255,), anchor=anchor, stroke_width=stroke, stroke_fill=stroke_fill + (255,))
    halo = layer.filter(ImageFilter.GaussianBlur(radius))
    for _ in range(max(1, round(strength))):
        canvas.alpha_composite(halo)
    canvas.alpha_composite(layer)


class Take:
    """A folder of PNGs (one per field), its log with the audio position of each, and its sound."""

    def __init__(self, folder):
        self.dir = Path(folder)
        self.cache = {}
        self.pos = {}
        log = self.dir / 'probe.log'
        text = log.read_text() if log.exists() else ''
        for field, sample in re.findall(r'frame (\d+) -> \S+ \(\d+x\d+\) audio (\d+)', text):
            self.pos[int(field)] = int(sample)
        audio = self.dir / 'audio.s16'
        self.audio = np.fromfile(audio, dtype='<i2').reshape(-1, 2) if audio.exists() else None

    def frame(self, field):
        if field not in self.cache:
            path = self.dir / f'{field:06}.png'
            path = path if path.exists() else self.dir / f'{field}.png'
            if len(self.cache) > 40:
                self.cache.clear()
            self.cache[field] = Image.open(path).convert('RGB').resize((GW, CH), Image.LANCZOS)
        return self.cache[field]

    def chunk(self, field):
        if self.audio is None or field not in self.pos:
            return np.zeros((SAMPLES, 2), np.int16)
        out = self.audio[self.pos[field]:self.pos[field] + SAMPLES]
        return np.pad(out, ((0, SAMPLES - len(out)), (0, 0)))

    def wave(self, field, span=14000, points=520):
        if self.audio is None or field not in self.pos:
            return np.zeros(points)
        mid = self.pos[field] + SAMPLES // 2
        seg = self.audio[max(0, mid - span):mid + span].astype(float).mean(axis=1)
        seg = np.pad(seg, (0, max(0, 2 * span - len(seg))))
        return np.abs(seg[:len(seg) // points * points].reshape(points, -1)).max(axis=1) / 32768


# ---------------------------------------------------------------- the panel

_panel_bg = None


def panel_base():
    global _panel_bg
    if _panel_bg is None:
        base = Image.new('RGBA', (CW - GW, CH), (0, 0, 0, 255))
        draw = ImageDraw.Draw(base)
        for y in range(CH):
            k = y / CH
            draw.line((0, y, CW - GW, y), fill=(int(14 + 10 * k), int(14 + 6 * k), int(32 + 18 * k), 255))
        for y in range(0, CH, 4):
            draw.line((0, y, CW - GW, y), fill=(0, 0, 0, 38))
        draw.line((0, 0, 0, CH), fill=(255, 64, 150, 255), width=3)
        _panel_bg = base
    panel = _panel_bg.copy()
    draw = ImageDraw.Draw(panel)
    draw.rounded_rectangle((24, 24, 112, 70), 8, fill=RED + (255,))
    draw.text((68, 47), version(), font=font(IMPACT, 34), fill=WHITE, anchor='mm')
    draw.text((126, 20), 'TEKKEN 3', font=font(DIN, 30), fill=WHITE)
    spaced(draw, 127, 52, 'SEGA SATURN', font(DIN, 17), GREY, gap=3)
    return panel


def caption_panel(lines, sub, colour, t, index, total):
    panel = panel_base()
    layer = Image.new('RGBA', panel.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    slide = ease(t / 0.3)
    big, y = font(IMPACT, 58), 200
    for line in lines.split('\n'):
        draw.text((24 + (1 - slide) * 60, y), line, font=big, fill=colour + (255,))
        y += 74
    draw.rectangle((24, y + 4, 24 + 120 * slide, y + 9), fill=colour + (255,))
    draw.text((24, y + 26), sub, font=font(DIN, 26), fill=(215, 218, 230, 255))
    for k in range(total):
        draw.ellipse((24 + 22 * k, 660, 36 + 22 * k, 672), fill=colour + (255,) if k == index else (70, 72, 90, 255))
    layer.putalpha(layer.getchannel('A').point(lambda v: int(v * ease(t / 0.2))))
    panel.alpha_composite(layer)
    return panel


def wrap(text, width):
    words, line, out = text.split(), '', []
    for word in words:
        if len(line) + len(word) + 1 > width and line:
            out.append(line)
            line = word
        else:
            line = (line + ' ' + word).strip()
    return out + [line]


def rows_panel(active, t, lanes=None, only=None):
    """The chip list; `active` names are lit. `lanes` draws the SH-2 blocks over the two SH-2 rows (illustration)."""
    panel = panel_base()
    layer = Image.new('RGBA', panel.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    y = 108
    pulse = 0.5 + 0.5 * math.sin(t * 7)
    for name, colour, role in [r for r in ROWS if only is None or r[0] in only]:
        on = name in active
        if on:
            draw.rounded_rectangle((12, y - 6, 308, y + 76), 8, fill=colour + (int(34 + 26 * pulse),))
            draw.rounded_rectangle((12, y - 6, 18, y + 76), 3, fill=colour + (255,))
        draw.text((30, y - 4), name, font=font(DIN, 34), fill=(colour if on else (112, 116, 134)) + (255,))
        for n, line in enumerate(wrap(role, 28)[:2]):
            draw.text((30, y + 32 + 16 * n), line, font=font(MENLO, 12), fill=(215, 218, 230, 255) if on else (92, 96, 114, 255))
        if name == 'CD-DA' and on:
            box = (268, y + 2, 296, y + 30)
            draw.ellipse(box, outline=colour + (255,), width=2)
            draw.arc(box, t * 360 % 360, t * 360 % 360 + 90, fill=WHITE + (255,), width=3)
        y += 84
    panel.alpha_composite(layer)
    if lanes:
        draw = ImageDraw.Draw(panel)
        period = 1 / 30
        for name, row_y, blocks in lanes:
            colour = BLUE if name == 'master' else GREEN
            draw.rectangle((24, row_y, 296, row_y + 22), fill=(10, 10, 20, 255))
            x = 24 - (t % period) / period * 90
            while x < 296:
                for label, share, strength in blocks:
                    w = 90 * share
                    left, right = max(24, x), min(296, x + w)
                    if right - left > 3:
                        draw.rectangle((left + 1, row_y + 2, right - 1, row_y + 20), fill=tuple(int(c * strength) for c in colour) + (255,))
                        if right - left > 30:
                            draw.text((left + 4, row_y + 5), label, font=font(MENLO, 9), fill=(0, 0, 0, 255))
                    x += w
        draw.text((24, 520), 'illustration, not a measurement', font=font(MENLO, 10), fill=(120, 124, 142, 255))
    return panel


def compose(game, panel):
    canvas = Image.new('RGBA', (CW, CH), (0, 0, 0, 255))
    canvas.paste(game.convert('RGBA'), (0, 0))
    canvas.alpha_composite(panel, (GW, 0))
    return canvas


# ---------------------------------------------------------------- the X-ray picture

def layer_rgba(image):
    pixels = np.asarray(image)
    alpha = (pixels.max(axis=2) > 8).astype(np.uint8) * 255
    out = Image.fromarray(np.dstack([pixels, alpha]), 'RGBA')
    return out


def coefficients(out_pts, in_pts):
    a, b = [], []
    for (x, y), (u, v) in zip(out_pts, in_pts):
        a.append([x, y, 1, 0, 0, 0, -u * x, -u * y])
        b.append(u)
        a.append([0, 0, 0, x, y, 1, -v * x, -v * y])
        b.append(v)
    return np.linalg.solve(np.array(a, float), np.array(b, float))


def project(point, yaw, pitch, cx, cy, dist=1900):
    x, y, z = point
    x1, z1 = x * math.cos(yaw) + z * math.sin(yaw), -x * math.sin(yaw) + z * math.cos(yaw)
    y2, z2 = y * math.cos(pitch) - z1 * math.sin(pitch), y * math.sin(pitch) + z1 * math.cos(pitch)
    s = dist / (dist - z2)
    return cx + x1 * s, cy - y2 * s


_grid = None


def stage_bg():
    global _grid
    if _grid is None:
        _grid = Image.new('RGBA', (GW, CH), (7, 9, 20, 255))
        draw = ImageDraw.Draw(_grid)
        for x in range(0, GW, 40):
            draw.line((x, 0, x, CH), fill=(24, 30, 56, 255))
        for y in range(0, CH, 40):
            draw.line((0, y, GW, y), fill=(24, 30, 56, 255))
    return _grid.copy()


def label_chip(canvas, x, y, name, sub, colour):
    layer = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    width = max(draw.textlength(name, font=font(IMPACT, 30)), draw.textlength(sub, font=font(MENLO, 13))) + 26
    x = min(max(8, x), GW - width - 8)
    y = min(max(8, y), CH - 74)
    draw.rounded_rectangle((x, y, x + width, y + 62), 8, fill=(8, 8, 18, 215), outline=colour + (255,), width=2)
    draw.text((x + 13, y + 4), name, font=font(IMPACT, 30), fill=colour + (255,))
    draw.text((x + 13, y + 41), sub, font=font(MENLO, 13), fill=(220, 224, 236, 255))
    canvas.alpha_composite(layer)


def stacked(layers, u, explode):
    """The three planes in perspective, `explode` 0..1 apart; `u` 0..1 turns the stack."""
    canvas = stage_bg()
    yaw = explode * (0.62 + 0.22 * math.sin(u * 2 * math.pi))
    pitch = explode * 0.28
    scale = 1 - 0.40 * explode
    sep = explode * 240
    w, h = GW * scale, CH * scale
    drawn = []
    for (name, colour, sub), image, depth in layers:
        z = depth * sep
        corners = [(-w / 2, h / 2, z), (w / 2, h / 2, z), (w / 2, -h / 2, z), (-w / 2, -h / 2, z)]
        out_pts = [project(p, yaw, pitch, GW / 2, CH / 2 + 10) for p in corners]
        coeff = coefficients(out_pts, [(0, 0), (GW, 0), (GW, CH), (0, CH)])
        plane = image.transform((GW, CH), Image.PERSPECTIVE, tuple(coeff), Image.BICUBIC)
        canvas.alpha_composite(plane)
        if explode > 0.02:
            line = Image.new('RGBA', (GW, CH), (0, 0, 0, 0))
            ImageDraw.Draw(line).polygon(out_pts, outline=colour + (int(255 * explode),), width=3)
            canvas.alpha_composite(line)
        drawn.append((name, colour, sub, out_pts))
    if explode > 0.3:
        fade = ease((explode - 0.3) / 0.4)
        top = Image.new('RGBA', (GW, CH), (0, 0, 0, 0))
        lines = ImageDraw.Draw(top)
        for slot, (name, colour, sub, pts) in enumerate(drawn):
            corner = min(pts, key=lambda p: p[1])
            lines.line((120, 74 + 84 * slot, corner[0], corner[1]), fill=colour + (200,), width=2)
            lines.ellipse((corner[0] - 5, corner[1] - 5, corner[0] + 5, corner[1] + 5), fill=colour + (255,))
        for slot, (name, colour, sub, pts) in enumerate(drawn):
            label_chip(top, 16, 16 + 84 * slot, name, sub, colour)
        top.putalpha(top.getchannel('A').point(lambda v: int(v * fade)))
        canvas.alpha_composite(top)
    return canvas


# ---------------------------------------------------------------- scenes (each yields (picture, sound chunk))

def silence():
    return np.zeros((SAMPLES, 2), np.int16)


def fight(take, f0, f1, caption, sub, colour, index, total, flash=True):
    n = (f1 - f0) // 2
    for i in range(n):
        t = i / FPS
        game = take.frame(f0 + 2 * i)
        canvas = compose(game, caption_panel(caption, sub, colour, t, index, total))
        if flash and i < 5:
            white = Image.new('RGBA', (CW, CH), (255, 255, 255, int(190 * (1 - i / 5))))
            canvas.alpha_composite(white)
        yield canvas, take.chunk(f0 + 2 * i)


def title(full):
    n = int(3.6 * FPS)
    for i in range(n):
        t = i / FPS
        game = full.frame(6000 + 2 * i).resize((CW, CH), Image.LANCZOS).filter(ImageFilter.GaussianBlur(3))
        canvas = game.convert('RGBA')
        canvas.alpha_composite(Image.new('RGBA', (CW, CH), (0, 0, 10, 150)))
        pop = ease(t / 0.35)
        glow_text(canvas, CW / 2, 150 - (1 - pop) * 60, 'TEKKEN 3', font(IMPACT, 190), WHITE, 18, True, 5, RED)
        draw = ImageDraw.Draw(canvas)
        spaced(draw, CW / 2, 378, 'FOR THE SEGA SATURN', font(DIN, 54), (235, 238, 250), gap=10, center=True)
        if t > 0.9:
            k = ease((t - 0.9) / 0.3)
            layer = Image.new('RGBA', (CW, CH), (0, 0, 0, 0))
            d = ImageDraw.Draw(layer)
            d.rounded_rectangle((CW / 2 - 150, 470, CW / 2 + 150, 590), 14, fill=RED + (int(255 * k),))
            d.text((CW / 2, 530), version(), font=font(IMPACT, 96), fill=WHITE + (int(255 * k),), anchor='mm')
            canvas.alpha_composite(layer)
        if t > 1.7:
            k = ease((t - 1.7) / 0.4)
            layer = Image.new('RGBA', (CW, CH), (0, 0, 0, 0))
            spaced(ImageDraw.Draw(layer), CW / 2, 624, 'THE TECHNICAL X-RAY CUT', font(MENLO, 20), TEAL + (int(255 * k),), gap=6, center=True)
            canvas.alpha_composite(layer)
        yield canvas, full.chunk(6000 + 2 * i)


def xray_opening(full, sheet):
    n = 3 * FPS
    for i in range(n):
        t = i / FPS
        field = WINDOW + 2 * (i % WINDOW_FRAMES)
        game = full.frame(field)
        edges = game.filter(ImageFilter.FIND_EDGES).point(lambda v: min(255, v * 3)).convert('L')
        neon = Image.merge('RGB', (edges.point(lambda v: v // 3), edges, edges)).filter(ImageFilter.GaussianBlur(0.6))
        neon = ImageChops.add(neon, Image.new('RGB', neon.size, (4, 8, 20)))
        sweep = int(ease(t / 1.8) * (CH + 40))
        picture = game.copy()
        picture.paste(neon.crop((0, 0, GW, min(CH, sweep))), (0, 0))
        canvas = picture.convert('RGBA')
        if sweep < CH + 20:
            ImageDraw.Draw(canvas).rectangle((0, sweep - 3, GW, sweep + 3), fill=TEAL + (255,))
        if t > 1.2:
            k = ease((t - 1.2) / 0.3)
            glow_text(canvas, GW / 2, 275, 'X-RAY', font(IMPACT, 190), WHITE, 16, True, 5, (0, 90, 90), strength=1 + k)
            spaced(ImageDraw.Draw(canvas), GW / 2, 480, 'WHAT EACH CHIP DOES', font(DIN, 44), TEAL, gap=9, center=True)
        yield compose(canvas, rows_panel(set(), t)), full.chunk(field)


def xray_buildup(full, planes):
    n = 5 * FPS
    stages = [(0, ('NBG0', AMBER, 'VDP2 · BACKDROP')), (1.4, ('RBG0', TEAL, 'VDP2 · ROTATING FLOOR')), (2.8, ('VDP1', MAGENTA, 'SPRITES · POLYGONS'))]
    for i in range(n):
        t = i / FPS
        field = WINDOW + 2 * (i % WINDOW_FRAMES)
        canvas = Image.new('RGBA', (GW, CH), (0, 0, 0, 255))
        shown = [k for k, (start, _) in enumerate(stages) if t >= start]
        for k in shown:
            canvas.alpha_composite(planes[k](field))
            age = t - stages[k][0]
            if age < 0.25:
                canvas.alpha_composite(Image.new('RGBA', (GW, CH), (255, 255, 255, int(110 * (1 - age / 0.25)))))
        name, colour, sub = stages[shown[-1]][1]
        label_chip(canvas, 24, CH - 90, name, sub, colour)
        if t > 4.0:
            k = ease((t - 4.0) / 0.5)
            canvas = Image.blend(canvas, full.frame(field).convert('RGBA'), k)
            label_chip(canvas, 24, CH - 90, 'FINAL FRAME', 'VDP2 + VDP1 added up', WHITE)
        active = {'VDP2'} if t < 2.8 else {'VDP1'} if t < 4.0 else {'VDP2', 'VDP1'}
        yield compose(canvas, rows_panel(active, t)), full.chunk(field)


def xray_stack(full, rgba, planes_info):
    n = 8 * FPS
    for i in range(n):
        t = i / FPS
        u = i / n
        field = WINDOW + 2 * (i % WINDOW_FRAMES)
        explode = ease((u - 0.06) / 0.2) * (1 - ease((u - 0.88) / 0.12))
        layers = [(planes_info[k], rgba[k](field), depth) for k, depth in ((0, -1.0), (1, 0.0), (2, 1.0))]
        picture = stacked(layers, u, explode)
        active = {'VDP2'} if u < 0.35 else {'VDP1'} if u < 0.65 else {'VDP2', 'VDP1'}
        yield compose(picture, rows_panel(active, t)), full.chunk(field)


def lane_blocks(shift):
    master = [('PREP', 0.40, 0.95), ('LIGHT', 0.26, 0.75), ('FLUSH', 0.12, 0.6), ('', 0.22, 0.18)]
    slave = [('TICK', 0.47, 0.95), ('', 0.03, 0.2), ('TICK', 0.47, 0.95), ('', 0.03, 0.2)]
    return master, slave


def xray_cpus(full):
    n = 5 * FPS
    for i in range(n):
        t = i / FPS
        field = WINDOW + 2 * (i % WINDOW_FRAMES)
        master, slave = lane_blocks(0)
        lanes = [('master', 380, master), ('slave', 470, slave)]
        panel = rows_panel({'SH-2 MASTER', 'SH-2 SLAVE'}, t, lanes, only={'SH-2 MASTER', 'SH-2 SLAVE'})
        for text, y, colour in (('MASTER', 358, BLUE), ('SLAVE', 448, GREEN)):
            ImageDraw.Draw(panel).text((24, y), text, font=font(MENLO, 11), fill=colour + (255,))
        canvas = full.frame(field).convert('RGBA')
        glow_text(canvas, 24, 618, 'TWO SH-2 CPUs · 28.6 MHz', font(IMPACT, 40), WHITE, 10, False, 2)
        yield compose(canvas, panel), full.chunk(field)


def xray_sound(full):
    n = 5 * FPS
    for i in range(n):
        t = i / FPS
        field = WINDOW + 2 * (i % WINDOW_FRAMES)
        canvas = full.frame(field).convert('RGBA')
        band = Image.new('RGBA', (GW, CH), (0, 0, 0, 0))
        d = ImageDraw.Draw(band)
        d.rectangle((0, 540, GW, CH), fill=(6, 6, 16, 205))
        wave = full.wave(field)
        for x, v in enumerate(wave):
            half = 3 + 62 * min(1.0, v * 2.2) ** 0.8
            d.line((x * GW / len(wave), 630 - half, x * GW / len(wave), 630 + half), fill=ORANGE + (255,), width=2)
        d.line((0, 630, GW, 630), fill=(255, 255, 255, 90))
        canvas.alpha_composite(band)
        glow_text(canvas, 24, 546, 'SCSP · SOUND', font(IMPACT, 36), ORANGE, 10, False, 2)
        yield compose(canvas, rows_panel({'SCSP', 'CD-DA'}, t)), full.chunk(field)


def hardware(path, work):
    start, end = HARDWARE_SPAN
    frames = work / 'hw'
    frames.mkdir()
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-ss', str(start), '-to', str(end), '-i', str(path), '-vf', f'fps={FPS}',
                    str(frames / '%04d.png')], check=True)
    raw = work / 'hw.s16'
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-ss', str(start), '-to', str(end), '-i', str(path), '-f', 's16le',
                    '-ar', str(RATE), '-ac', '2', str(raw)], check=True)
    audio = np.fromfile(raw, dtype='<i2').reshape(-1, 2)
    files = sorted(frames.glob('*.png'))
    for i, file in enumerate(files):
        t = i / FPS
        src = Image.open(file).convert('RGB')
        back = src.resize((GW, CH), Image.LANCZOS).filter(ImageFilter.GaussianBlur(14))
        back = ImageChops.multiply(back, Image.new('RGB', back.size, (90, 90, 90)))
        h = round(src.height * GW / src.width)
        back.paste(src.resize((GW, h), Image.LANCZOS), (0, (CH - h) // 2))
        canvas = back.convert('RGBA')
        panel = caption_panel('REAL\nSATURN', 'running on the console', ORANGE, t, 0, 1)
        draw = ImageDraw.Draw(panel)
        draw.text((24, 450), 'SAROO cartridge,', font=font(MENLO, 13), fill=(215, 218, 230, 255))
        draw.text((24, 470), 'filmed off the TV.', font=font(MENLO, 13), fill=(215, 218, 230, 255))
        chunk = audio[i * SAMPLES:(i + 1) * SAMPLES]
        yield compose(canvas, panel), np.pad(chunk, ((0, SAMPLES - len(chunk)), (0, 0)))


def end_card(full):
    n = 6 * FPS
    for i in range(n):
        t = i / FPS
        game = full.frame(7550 + 2 * (i % 30)).resize((CW, CH), Image.LANCZOS).filter(ImageFilter.GaussianBlur(5))
        canvas = game.convert('RGBA')
        canvas.alpha_composite(Image.new('RGBA', (CW, CH), (0, 0, 10, 190)))
        k = ease(t / 0.4)
        glow_text(canvas, CW / 2, 70 + (1 - k) * 30, f'GET {version()}', font(IMPACT, 130), WHITE, 14, True, 4, RED)
        draw = ImageDraw.Draw(canvas)
        y = 270
        for line in LINKS:
            draw.text((CW / 2, y), line, font=font(MENLO, 24), fill=WHITE if line.startswith('Download') else (200, 204, 220), anchor='ma')
            y += 62
        yield canvas, silence()


# ---------------------------------------------------------------- assembly

def encode(scenes, out, work):
    """Pipe every frame into ffmpeg and gather the sound, scene by scene (a short fade at each end)."""
    video = work / 'video.mp4'
    pipe = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{CW}x{CH}', '-r', str(FPS),
                             '-i', '-', '-c:v', 'libx264', '-crf', '18', '-preset', 'medium', '-pix_fmt', 'yuv420p', str(video)],
                            stdin=subprocess.PIPE)
    sound, count = [], 0
    for scene in scenes:
        chunks = []
        for picture, audio in scene:
            pipe.stdin.write(picture.convert('RGB').tobytes())
            chunks.append(audio)
            count += 1
        track = np.concatenate(chunks).astype(float) if chunks else np.zeros((0, 2))
        rms = math.sqrt((track ** 2).mean()) if len(track) else 0
        if rms > 50:
            track *= min(8.0, 5200 / rms)
        fade = min(len(track), RATE // 12)
        if fade:
            ramp = np.linspace(0, 1, fade)[:, None]
            track[:fade] *= ramp
            track[-fade:] *= ramp[::-1]
        sound.append(np.clip(track, -32000, 32000).astype('<i2'))
    pipe.stdin.close()
    if pipe.wait():
        raise SystemExit('ffmpeg failed')
    wav = work / 'sound.s16'
    np.concatenate(sound).tofile(wav)
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', str(video), '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', str(wav),
                    '-c:v', 'copy', '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', str(out)], check=True)
    print(f'{out}: {count / FPS:.1f} s, {out.stat().st_size / 1048576:.1f} MiB')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--takes', type=Path, required=True)
    p.add_argument('--hardware', type=Path, required=True, help='the console video (a phone clip of the TV)')
    p.add_argument('--out', type=Path, required=True)
    args = p.parse_args()
    takes = {name: Take(args.takes / name) for name in ('full', 'vdp1', 'vdp2', 'rbg0', 'nbg0', 'ball')}
    full = takes['full']

    def flat(name):
        return lambda field: layer_rgba(takes[name].frame(field))
    info = [('NBG0', AMBER, 'VDP2 · BACKDROP'), ('RBG0', TEAL, 'VDP2 · ROTATING FLOOR'), ('VDP1', MAGENTA, 'SPRITES · POLYGONS')]
    planes = [flat('nbg0'), flat('rbg0'), flat('vdp1')]

    def scenes(work):
        yield title(full)
        total = len(MONTAGE) + 1
        for k, (name, f0, f1, caption, sub, colour) in enumerate(MONTAGE):
            yield fight(takes[name], f0, f1, caption, sub, colour, k, total)
        name, f0, f1, caption, sub, colour = BALL
        yield fight(takes[name], f0, f1, caption, sub, colour, total - 1, total)
        yield xray_opening(full, None)
        yield xray_buildup(full, planes)
        yield xray_stack(full, planes, info)
        yield xray_cpus(full)
        yield xray_sound(full)
        yield hardware(args.hardware, work)
        yield end_card(full)
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        encode(scenes(work), args.out, work)


if __name__ == '__main__':
    main()
