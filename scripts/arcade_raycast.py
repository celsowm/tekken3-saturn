"""Bake Namco System 12 arcade stages into the same cylinder and floor as the PS1 stage packs.

The arcade stage data is decoded by Tekken3Remake's tools/remake_import/arcade.py (the
user's own MAME tekken3 ROM set).  This module turns those decoded scenes into the VDP2
layers src/saturn/stage_vdp2.c draws: a 2048 x 352 equirectangular cylinder (scene in
depth plus the arcade sky behind it) and a 512 x 256 repeating floor bitmap.

Scene placement follows Tekken3Remake's remake/presentation/stage/stage_view.gd
(PolyForm Noncommercial 1.0.0, Copyright (c) 2026 n0madic; see NOTICE.md): the TMD is
scaled by 10 about the fighters' midpoint, its row 1 by scene_y_scale, and its origin is
scene_height (50) units below the floor.  The sky is a screen-space scroll in the arcade;
baking it into the cylinder samples the infinite strip at arcade frame scale and
blends the wrap behind the default view.  The arcade floor's 10 x 10
tile entries are 64 x 64 pictures, which is the resolution of the VDP2 floor bitmap.
"""
from __future__ import annotations

import math
import struct
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ARCADE_IMPORT = ROOT / "third_party/Tekken3Remake/tools/remake_import"
if str(ARCADE_IMPORT) not in sys.path:
    sys.path.insert(0, str(ARCADE_IMPORT))

import arcade  # noqa: E402

# The PS1 stage cylinder (src/game/stage_format.h).
COLUMNS = 2048
ROWS = 352
TAN_TOP = 52429 / 65536.0
ROWS_PER_TAN = 19202048 / 65536.0
BAKE_HEIGHT = 1100.0
FRAME_TAN_Y = 138.0 / 500.0       # the 4:3 frame's half-height tangent at H = 500
SKY_TOP = 240.0                    # the arcade sky's 512 x 480 screen centre row
LOWER_FILL_END = 360               # the arcade's lower fill stops at 3/4 of 480 lines

# Scene placement (arcade.py / stage_view.gd).
SCENE_SCALE = 10.0
SCENE_HEIGHT = 50.0
SCENE_Y_SCALE = 0.95
SCENE_Y_SCALE_STAGE3 = 0.95 * 0.7

# Floor tile entries are 64 x 64 texels; 10 x 10 entries per pattern, 2,500 units a tile.
FLOOR_TILE = 64
FLOOR_TILES = 10
FLOOR_TILE_UNITS = 2500


def srgb_to_linear_lut() -> np.ndarray:
    v = np.arange(256, dtype=np.float64) / 255.0
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


LINEAR_LUT = srgb_to_linear_lut()


def linear_to_rgb555(linear: np.ndarray) -> np.ndarray:
    """Linear RGB (..., 3) to RGB555 words with bit 15 set (opaque)."""
    x = np.maximum(linear, 0.0)
    srgb = np.where(x <= 0.0031308, x * 12.92, 1.055 * np.power(x, 1.0 / 2.4) - 0.055)
    q = np.clip(np.rint(np.clip(srgb, 0.0, 1.0) * 31.0), 0, 31).astype(np.int32)
    return 0x8000 | q[..., 0] | (q[..., 1] << 5) | (q[..., 2] << 10)


def rgb8_to_rgb555(colour) -> int:
    r, g, b = (min(31, (int(c) * 31 + 127) // 255) for c in colour)
    return 0x8000 | r | (g << 5) | (b << 10)


def rgb555_of_texels(rgba: np.ndarray) -> np.ndarray:
    """RGBA uint8 texels (alpha 0 transparent) to RGB555, 0 transparent."""
    q = (rgba[..., :3].astype(np.int32) * 31 + 127) // 255
    word = 0x8000 | q[..., 0] | (q[..., 1] << 5) | (q[..., 2] << 10)
    return np.where(rgba[..., 3] != 0, word, 0)


def page_tables(corners, vram) -> tuple[dict[str, np.ndarray], dict[str, tuple[int, int, int, int]]]:
    """The RGBA page picture of every material key and the texture windows (key -> x, y, w, h)."""
    pages: dict[str, np.ndarray] = {}
    windows: dict[str, tuple[int, int, int, int]] = {}
    for key, _, _, _, _ in corners:
        if key in pages:
            continue
        if key == arcade.UNTEXTURED:
            pages[key] = np.full((256, 256, 4), 255, dtype=np.uint8)
            continue
        parts = key.split("_")
        cba, tsb = int(parts[0], 16), int(parts[1], 16)
        pages[key] = arcade.page_picture(vram, cba, tsb)
        if len(parts) > 2:
            windows[key] = tuple(int(p) for p in parts[2:6])
    return pages, windows


def _unwrap_phi(phi: np.ndarray) -> np.ndarray:
    """Three angles in [0, 2 pi), shifted by whole turns to the smallest range."""
    a = phi.copy()
    if a.max() - a.min() > math.pi:
        shifted = np.where(a < math.pi, a + 2.0 * math.pi, a)
        if shifted.max() - shifted.min() < a.max() - a.min():
            a = shifted
        else:
            shifted = np.where(a >= math.pi, a - 2.0 * math.pi, a)
            if shifted.max() - shifted.min() < a.max() - a.min():
                a = shifted
    return a


# The carousel's initial pose (Tekken3Remake tools/research/arcade_props_sim.py,
# PolyForm Noncommercial 1.0.0; see NOTICE.md): four props, positions in scene units
# (y down), angles in 4096 units a turn.
CAROUSEL_START_POSITIONS = ((0, -300, 0xC1C), (0, -300, 0xC1C), (0, -300, 0xC1C), (0, 0, 0))
CAROUSEL_START_ANGLES = ((0, 0x955, 0), (0, 0, 0), (0, 0x800, 0), (0, 0x800, 0))


def _axis_rotation(axis: int, angle_units: int) -> np.ndarray:
    a = angle_units * 2.0 * math.pi / 4096.0
    c, s = math.cos(a), math.sin(a)
    if axis == 0:
        return np.array([[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]])
    if axis == 1:
        return np.array([[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]])
    return np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]])


def prop_pose_corners(corners, position, angles, kind: str = "carousel"):
    """Transform a prop's local corners to its scene pose (RotMatrix Rx*Ry*Rz / Ry*Rx*Rz)."""
    rx = _axis_rotation(0, angles[0])
    ry = _axis_rotation(1, angles[1])
    rz = _axis_rotation(2, angles[2])
    turn = (ry @ rx @ rz) if kind == "helicopter" else (rx @ ry @ rz)
    p = np.array(position, dtype=np.float64)
    out = []
    for key, vertex, u, v, factor in corners:
        q = turn @ np.array(vertex, dtype=np.float64) + p
        out.append((key, (float(q[0]), float(q[1]), float(q[2])), u, v, factor))
    return out


class ArcadeScene:
    """Triangles of an arcade scene TMD, placed and textured as the arcade draws them."""

    def __init__(self, corners, vram, y_scale: float = SCENE_Y_SCALE, columns: int = COLUMNS,
                 rows: int = ROWS, supersample: int = 1, cull_back: bool = True):
        self.columns = columns * supersample
        self.rows = rows * supersample
        self.supersample = supersample
        self.rows_per_tan = ROWS_PER_TAN * supersample
        self.eye = np.array([0.0, -BAKE_HEIGHT, 0.0], dtype=np.float64)
        pages, windows = page_tables(corners, vram)
        keys = list(pages)
        page_index = {k: i for i, k in enumerate(keys)}
        self.pages = [pages[k] for k in keys]
        self.page_words = [rgb555_of_texels(p) for p in self.pages]
        self.pages_linear = [LINEAR_LUT[p[..., :3].astype(np.int32)] for p in self.pages]
        self.pages_alpha = [p[..., 3] for p in self.pages]
        # Triangle arrays; every three corners of `corners` are one triangle.
        tris, uvs, facs, pidx, win = [], [], [], [], []
        for i in range(0, len(corners) - 2, 3):
            tri = corners[i:i + 3]
            pos = np.array([[SCENE_SCALE * c[1][0],
                             SCENE_HEIGHT + SCENE_SCALE * y_scale * c[1][1],
                             SCENE_SCALE * c[1][2]] for c in tri], dtype=np.float64)
            if cull_back:
                normal = np.cross(pos[1] - pos[0], pos[2] - pos[0])
                if float(np.dot(normal, pos[0] - self.eye)) <= 0.0:
                    continue
            tris.append(pos)
            uvs.append([[float(c[2]), float(c[3])] for c in tri])
            facs.append([[float(x) for x in c[4]] for c in tri])
            pidx.append(page_index[tri[0][0]])
            w = windows.get(tri[0][0])
            win.append(w if w is not None else (0, 0, 0, 0))
        self.tris = np.array(tris, dtype=np.float64) if tris else np.zeros((0, 3, 3), dtype=np.float64)
        self.uvs = np.array(uvs, dtype=np.float64) if uvs else np.zeros((0, 3, 2), dtype=np.float64)
        self.facs = np.array(facs, dtype=np.float64) if facs else np.zeros((0, 3, 3), dtype=np.float64)
        self.pidx = np.array(pidx, dtype=np.int32) if pidx else np.zeros((0,), dtype=np.int32)
        self.win = np.array(win, dtype=np.int32) if win else np.zeros((0, 4), dtype=np.int32)
        # Ray directions of every cylinder texel centre, PS1 axes (y down).
        phi = 2.0 * math.pi * (np.arange(self.columns) + 0.5) / self.columns
        tan = TAN_TOP - (np.arange(self.rows) + 0.5) / self.rows_per_tan
        self.dirs = np.stack([
            np.broadcast_to(np.sin(phi)[None, :], (self.rows, self.columns)),
            np.broadcast_to(-tan[:, None], (self.rows, self.columns)),
            np.broadcast_to(np.cos(phi)[None, :], (self.rows, self.columns)),
        ], axis=-1).astype(np.float64)

    def _project(self, pos: np.ndarray):
        """(columns, rows) projection of the three vertices; returns (u, v, rho)."""
        d = pos - self.eye
        rho = np.hypot(d[:, 0], d[:, 2])
        phi = np.mod(np.arctan2(d[:, 0], d[:, 2]), 2.0 * math.pi)
        phi = _unwrap_phi(phi)
        u = phi / (2.0 * math.pi) * self.columns - 0.5
        with np.errstate(divide="ignore", invalid="ignore"):
            tan = -d[:, 1] / rho
        v = (TAN_TOP - tan) * self.rows_per_tan
        return u, v, rho

    def cast(self):
        """Cast the scene; returns (colour RGB555 image, depth image)."""
        rows, columns = self.rows, self.columns
        depth = np.full((rows, columns), np.inf, dtype=np.float64)
        colour = np.zeros((rows, columns), dtype=np.int32)
        depth_flat = depth.reshape(-1)
        colour_flat = colour.reshape(-1)
        eye = self.eye
        stack = []
        for k in range(len(self.tris)):
            stack.append((self.tris[k], self.uvs[k], self.facs[k], int(self.pidx[k]),
                          self.win[k], 0))
        while stack:
            pos, uv, fac, pi, w, level = stack.pop()
            u, v, rho = self._project(pos)
            if not np.isfinite(v).all() or (rho < 1e-6).any():
                if level < 4:
                    stack.extend(self._split(pos, uv, fac, pi, w, level))
                continue
            u_min, u_max = float(u.min()), float(u.max())
            v_min, v_max = float(v.min()), float(v.max())
            # A triangle that spans a large part of the turn or the cylinder's rows
            # is split so its projected bounding box stays tight.
            if level < 3 and (u_max - u_min > columns / 4.0 or v_max - v_min > rows / 2.0):
                stack.extend(self._split(pos, uv, fac, pi, w, level))
                continue
            x0, x1 = int(math.floor(u_min)) - 1, int(math.ceil(u_max)) + 2
            y0, y1 = int(math.floor(v_min - 0.5)) - 1, int(math.ceil(v_max - 0.5)) + 2
            if x1 <= 0 or x0 >= columns or y1 <= 0 or y0 >= rows:
                continue
            y0, y1 = max(y0, 0), min(y1, rows)
            if x1 - x0 > columns:
                x0, x1 = 0, columns
            if y0 >= y1 or x0 >= x1:
                continue
            x_idx = np.arange(x0, x1) % columns
            y_idx = np.arange(y0, y1)
            if len(np.unique(x_idx)) != len(x_idx):
                # Wrap duplicates would double-test; use a contiguous slice instead.
                x0, x1 = max(0, x0), min(columns, x1)
                x_idx = np.arange(x0, x1)
                if len(x_idx) == 0:
                    continue
            d = self.dirs[np.ix_(y_idx, x_idx)].reshape(-1, 3)
            v0, v1, v2 = pos
            e1, e2 = v1 - v0, v2 - v0
            tvec = eye - v0
            pvec = np.stack([
                d[:, 1] * e2[2] - d[:, 2] * e2[1],
                d[:, 2] * e2[0] - d[:, 0] * e2[2],
                d[:, 0] * e2[1] - d[:, 1] * e2[0],
            ], axis=1)
            det = pvec @ e1
            ok = np.abs(det) > 1e-12
            if not ok.any():
                continue
            inv = np.zeros_like(det)
            inv[ok] = 1.0 / det[ok]
            uu = (pvec @ tvec) * inv
            qvec = np.cross(tvec, e1)
            vv = (d @ qvec) * inv
            tt = float(e2 @ qvec) * inv
            hit = ok & (uu >= -1e-7) & (vv >= -1e-7) & (uu + vv <= 1.0 + 1e-7) & (tt > 0.0)
            if not hit.any():
                continue
            hidx = np.nonzero(hit)[0]
            flat = (y_idx[:, None] * columns + x_idx[None, :]).reshape(-1)[hidx]
            # Nearest only.
            keep = tt[hidx] < depth_flat[flat]
            if not keep.any():
                continue
            hidx = hidx[keep]
            flat = flat[keep]
            b1, b2 = uu[hidx], vv[hidx]
            b0 = 1.0 - b1 - b2
            w0, w1, w2 = b0[:, None], b1[:, None], b2[:, None]
            tex_u = np.rint(w0[:, 0] * uv[0, 0] + w1[:, 0] * uv[1, 0] + w2[:, 0] * uv[2, 0]).astype(np.int64)
            tex_v = np.rint(w0[:, 0] * uv[0, 1] + w1[:, 0] * uv[1, 1] + w2[:, 0] * uv[2, 1]).astype(np.int64)
            if w[2] > 0:
                tex_u = w[0] + np.mod(tex_u, int(w[2]))
                tex_v = w[1] + np.mod(tex_v, int(w[3]))
            else:
                tex_u &= 255
                tex_v &= 255
            alpha = self.pages_alpha[pi][tex_v, tex_u]
            opaque = alpha != 0
            if not opaque.any():
                continue
            hidx = hidx[opaque]
            flat = flat[opaque]
            tex_u, tex_v = tex_u[opaque], tex_v[opaque]
            b0, b1, b2 = b0[opaque], b1[opaque], b2[opaque]
            keep = tt[hidx] < depth_flat[flat]
            if not keep.any():
                continue
            hidx, flat = hidx[keep], flat[keep]
            tex_u, tex_v = tex_u[keep], tex_v[keep]
            b0, b1, b2 = b0[keep], b1[keep], b2[keep]
            factor = (b0[:, None] * fac[0] + b1[:, None] * fac[1] + b2[:, None] * fac[2])
            linear = self.pages_linear[pi][tex_v, tex_u] * factor
            words = linear_to_rgb555(linear)
            depth_flat[flat] = tt[hidx]
            colour_flat[flat] = words
        return colour, depth

    @staticmethod
    def _split(pos, uv, fac, pi, w, level):
        """Four midpoint subtriangles (linear in position, uv and colour factor)."""
        p01 = 0.5 * (pos[0] + pos[1])
        p12 = 0.5 * (pos[1] + pos[2])
        p20 = 0.5 * (pos[2] + pos[0])
        u01 = 0.5 * (uv[0] + uv[1])
        u12 = 0.5 * (uv[1] + uv[2])
        u20 = 0.5 * (uv[2] + uv[0])
        f01 = 0.5 * (fac[0] + fac[1])
        f12 = 0.5 * (fac[1] + fac[2])
        f20 = 0.5 * (fac[2] + fac[0])
        return [
            (np.array([pos[0], p01, p20]), np.array([uv[0], u01, u20]), np.array([fac[0], f01, f20]), pi, w, level + 1),
            (np.array([p01, pos[1], p12]), np.array([u01, uv[1], u12]), np.array([f01, fac[1], f12]), pi, w, level + 1),
            (np.array([p20, p12, pos[2]]), np.array([u20, u12, uv[2]]), np.array([f20, f12, fac[2]]), pi, w, level + 1),
            (np.array([p01, p12, p20]), np.array([u01, u12, u20]), np.array([f01, f12, f20]), pi, w, level + 1),
        ]


SKY_FRAME_HALF_TAN_X = 184.0 / 500.0   # the 4:3 frame half-width in view-plane units
SKY_FRAME_HALF_TAN_Y = 138.0 / 500.0   # and half-height (240 lines / 1.739)
# Strip pixels per full turn that make the cylinder's screen-centre sky scale
# equal to the arcade's 512-pixel strip across the 4:3 frame.
SKY_STRIP_PX_PER_TURN = 2.0 * math.pi * (256.0 / SKY_FRAME_HALF_TAN_X)


def _colour_word(word: int):
    return [word & 0xFF, (word >> 8) & 0xFF, (word >> 16) & 0xFF] if word >> 24 else None


def _sky_info(arc, number: int):
    """The sky record fields of Tekken3Remake's arcade.py, without building its strip.

    The record layout and rules are from Tekken3Remake tools/remake_import/arcade.py
    (PolyForm Noncommercial 1.0.0; see NOTICE.md).  Only the fields this bake needs
    are returned; the tile/cell data is decoded once per unique tile.
    """
    cols, rows, tex, cluts, cell_map, offset, span = arc.prog_values(
        "<hhIIIhH", arcade.SKY_RECORDS + arcade.SKY_RECORD * number)
    tint, upper, lower = arc.prog_values("<3I", arcade.SKY_COLOURS + 12 * number)
    step = span * arcade.SKY_TURN // 360
    map_width = (0x2D000 // span) >> 6
    turn_pixels = (arcade.SKY_TURN << 9) / step
    kind = ("gradient" if number == arcade.SKY_GRADIENT_STAGE
            else "fill" if number == arcade.SKY_FILL_STAGE else "tiles")
    info = {
        "kind": kind, "rows": rows, "columns": cols, "map_width": map_width,
        "span": span, "step": step, "turn_pixels": turn_pixels, "offset": offset,
        "pitch_scale": arc.prog_values("<h", arcade.SKY_PITCH + 2 * number)[0],
        "clamp_top": number in arcade.SKY_CLAMP_TOP_STAGES,
        "clamp_bottom": arcade.SKY_CLAMP_BOTTOM.get(number),
        "tint": [tint & 0xFF, (tint >> 8) & 0xFF, (tint >> 16) & 0xFF],
        "upper_fill": _colour_word(upper), "lower_fill": _colour_word(lower),
        "lower_cells": [lower & 0xFF, (lower >> 8) & 0xFF, (lower >> 16) & 0xFF],
        "gradient": ([list(c) for c in arcade.SKY_GRADIENT]
                     if number == arcade.SKY_GRADIENT_STAGE else None),
        "screen": [arcade.SKY_SCREEN_WIDTH, 480],
    }
    return info, (tex, cluts, cell_map)


def _sky_tiles(arc, vram, number: int, info, raw):
    """RGB555 64 x 64 tiles (rows, cols, 64, 64) and the retouched cell map bytes."""
    tex, cluts, cell_map = raw
    rows, cols, map_width = int(info["rows"]), int(info["columns"]), int(info["map_width"])
    words = arc.prog_values(f"<{rows * cols}H", tex)
    clut_ids = arc.prog_values(f"<{rows * cols}H", cluts)
    cells = np.frombuffer(arc.prog(cell_map, rows * map_width), dtype=np.uint8)
    stack = np.zeros((rows, cols, 64, 64), dtype=np.int32)
    for row in range(rows):
        for tc in range(cols):
            k = row * cols + tc
            w = words[k]
            tsb = (w >> 8) & 0xF | ((w >> 12) & 1) << 4 | ((w >> 13) & 1) << 11
            u, v = 64 * (w & 3), 64 * ((w >> 2) & 3)
            tile = arcade.page_picture(vram, clut_ids[k], tsb)[v:v + 64, u:u + 64]
            if arcade.SKY_FLIPPED_ROWS.get(number) == row:
                tile = tile[::-1]
            rgb = tile[..., :3].astype(np.float64)
            q = np.clip(np.rint(rgb * 31.0 / 255.0), 0, 31).astype(np.int32)
            stack[row, tc] = 0x8000 | q[..., 0] | (q[..., 1] << 5) | (q[..., 2] << 10)
    return stack, cells


def _sky_row_words(info, tile_stack, cells, lower_word: int, tint_word: int, row_idx: int, u):
    """RGB555 words at one arcade picture row for horizontal strip offsets `u` (pixels)."""
    cols, map_width = int(info["columns"]), int(info["map_width"])
    rt, ty = divmod(int(row_idx), 64)
    pix = np.floor(np.asarray(u, dtype=np.float64)).astype(np.int64)
    tcol = np.floor_divide(pix, 64)
    px = np.mod(pix, 64)
    tcols = np.mod(tcol, cols)
    mapcols = np.mod(tcol, map_width)
    cell = cells[rt * map_width + mapcols].astype(np.int32)
    # The arcade skips cells below '1'; the remake retouches them as their own tile.
    cell = np.where(cell < arcade.SKY_TILE, arcade.SKY_TILE, cell)
    words = tile_stack[rt, tcols, ty, px]
    is_tile = cell == arcade.SKY_TILE
    is_lower = cell == arcade.SKY_FILL_LOWER
    is_tint = cell == arcade.SKY_FILL_TINT
    words = np.where(is_lower, lower_word, words)
    words = np.where(is_tint, tint_word, words)
    return np.where(is_tile | is_lower | is_tint, words, 0x8000).astype(np.int32)


def _sky_vertical(info, rows: int, supersample: int):
    """Per output row: (kind, arcade picture row) for the sky's elevation mapping."""
    nrows = rows * supersample
    tan = TAN_TOP - (np.arange(nrows) + 0.5) / (ROWS_PER_TAN * supersample)
    j = SKY_TOP - SKY_TOP * tan / FRAME_TAN_Y
    y = float(info["offset"])
    if info["clamp_top"]:
        y = min(y, 0.0)
    if info["clamp_bottom"] is not None:
        y = max(y, float(info["clamp_bottom"]))
    rows_px = int(info["rows"]) * 64
    kinds, indices = [], []
    for r in range(nrows):
        row_f = j[r] - y
        if row_f < 0.0:
            kinds.append("upper")
            indices.append(-1)
        elif row_f < rows_px:
            row_idx = int(math.floor(row_f))
            if row_idx < 0:
                kinds.append("upper")
                indices.append(-1)
            else:
                kinds.append("row")
                indices.append(row_idx)
        elif info["lower_fill"] is not None and j[r] < LOWER_FILL_END:
            kinds.append("lower")
            indices.append(-1)
        else:
            kinds.append("black")
            indices.append(-1)
    return kinds, indices, y


def _sky_bias(info, tile_stack, cells, lower_word: int, tint_word: int,
              columns: int, strip_px_per_turn: float):
    """Choose the cylinder column offset that puts the wrap behind the default view.

    Returns (bias columns, seam mismatch, seam blend width).  The sky content is sampled
    from the infinite strip (independent tile-art and cell-map periods), so the only
    discontinuity is where the cylinder wraps; the search keeps that wrap behind the
    default camera and picks the closest matching phase within +-45 degrees of it.
    """
    kinds, indices, _y = _sky_vertical(info, ROWS, 1)
    valid = [(r, indices[r]) for r in range(ROWS) if kinds[r] == "row"]
    lo = columns // 2 - columns // 8
    hi = columns // 2 + columns // 8
    biases = np.arange(lo, hi + 1, dtype=np.int64)
    u_first = 256.0 + strip_px_per_turn * (0.5 - biases) / columns
    u_last = 256.0 + strip_px_per_turn * (columns - 0.5 - biases) / columns
    cost = np.zeros(len(biases), dtype=np.float64)
    for _r, row_idx in valid:
        a = _sky_row_words(info, tile_stack, cells, lower_word, tint_word, row_idx, u_first)
        b = _sky_row_words(info, tile_stack, cells, lower_word, tint_word, row_idx, u_last)
        d = (np.abs((a & 31) - (b & 31)) + np.abs(((a >> 5) & 31) - ((b >> 5) & 31)) +
             np.abs(((a >> 10) & 31) - ((b >> 10) & 31))) / 3.0
        cost += d
    if valid:
        cost /= len(valid)
    else:
        cost[:] = 0.0
    best = int(biases[int(cost.argmin())])
    return best, float(cost.min()), float(cost.max())


def periodic_strip(picture: np.ndarray, period: int, blend: int = 0) -> np.ndarray:
    """The first `period` columns of a sky strip, optionally blended at the seam.

    Kept for the bake's synthetic tests and for callers comparing the old truncated
    strip; the cylinder itself now samples the infinite strip (independent tile and
    cell-map periods) and blends only the single cylinder wrap.
    """
    strip = picture[:, :period, :3].astype(np.float64).copy()
    if blend > 0:
        b = min(blend, period)
        first = strip[:, :1, :]
        t = ((np.arange(b) + 0.5) / b)[None, :, None]
        strip[:, period - b:, :] = (1.0 - t) * strip[:, period - b:, :] + t * first
    return strip


def _mix_words(a: np.ndarray, b: np.ndarray, t: np.ndarray) -> np.ndarray:
    out = np.zeros(len(a), dtype=np.int32)
    for k in range(3):
        qa = (a >> (5 * k)) & 31
        qb = (b >> (5 * k)) & 31
        q = np.clip(np.rint(qa * (1.0 - t) + qb * t), 0, 31).astype(np.int32)
        out |= q << (5 * k)
    return out | 0x8000


def sky_cylinder(arc, vram, number: int, columns: int = COLUMNS, rows: int = ROWS,
                 supersample: int = 1, blend_seam: int = 48,
                 scale_to_frame: bool = True) -> tuple[np.ndarray, dict]:
    """The arcade sky as an opaque RGB555 cylinder image and a manifest record.

    The arcade sky is a screen-space strip; the cylinder samples its infinite strip
    (tile art period `columns` tiles, cell-map period `map_width` tiles) over a full
    turn.  By default the strip scale matches the arcade's 512-pixel frame at screen
    centre; the wrap is placed behind the default view and cross-faded there.
    """
    info, raw = _sky_info(arc, number)
    cols, nrows = columns * supersample, rows * supersample
    out = np.zeros((nrows, cols), dtype=np.int32)
    kind = info["kind"]
    if kind == "gradient":
        tan = TAN_TOP - (np.arange(nrows) + 0.5) / (ROWS_PER_TAN * supersample)
        j = SKY_TOP - SKY_TOP * tan / FRAME_TAN_Y
        top, bottom = (np.array(c, dtype=np.float64) for c in info["gradient"])
        row_f = j - 0.0
        t = np.clip(row_f / 192.0, 0.0, 1.0)[:, None]
        rgb = np.where((row_f < 0.0)[:, None], top[None, :], top[None, :] + (bottom - top)[None, :] * t)
        rgb = np.where((j >= LOWER_FILL_END)[:, None], 0.0, rgb)
        q = np.clip(np.rint(rgb * 31.0 / 255.0), 0, 31).astype(np.int32)
        out[:] = 0x8000 | q[:, 0][:, None] | (q[:, 1][:, None] << 5) | (q[:, 2][:, None] << 10)
        record = {"kind": kind, "gradient": info["gradient"], "period": None,
                  "map_period": None, "seam_blend": 0, "column_offset": 0,
                  "seam_mismatch": 0.0, "horizontal_scale": 1.0, "scroll_rate_ratio": 1.0}
        return out, record
    if kind == "fill":
        fill = info["upper_fill"] or (0, 0, 0)
        out[:] = rgb8_to_rgb555(fill)
        record = {"kind": kind, "fill": list(fill), "period": None, "map_period": None,
                  "seam_blend": 0, "column_offset": 0, "seam_mismatch": 0.0,
                  "horizontal_scale": 1.0, "scroll_rate_ratio": 1.0}
        return out, record
    # Tiles.
    cols_tiles = int(info["columns"])
    map_width = int(info["map_width"])
    map_period = map_width * 64
    turn_pixels = float(info["turn_pixels"])
    strip_px_per_turn = SKY_STRIP_PX_PER_TURN if scale_to_frame else float(map_period)
    upper = info["upper_fill"]
    lower = info["lower_fill"]
    upper_word = rgb8_to_rgb555(upper) if upper is not None else 0x8000
    lower_word = rgb8_to_rgb555(lower) if lower is not None else 0x8000
    # Map cells use the RGB bytes even when the below-sky fill is disabled.
    lower_cell_word = rgb8_to_rgb555(info["lower_cells"])
    tint_word = rgb8_to_rgb555(info["tint"])
    tile_stack, cells = _sky_tiles(arc, vram, number, info, raw)
    bias, seam_min, seam_max = _sky_bias(info, tile_stack, cells, lower_cell_word, tint_word,
                                         columns, strip_px_per_turn)
    blend = 0 if seam_min < 0.5 else int(blend_seam)
    kinds, indices, y = _sky_vertical(info, rows, supersample)
    # Horizontal strip offset of each output column centre.  Column c is world yaw
    # 2*pi*(c+0.5-bias)/columns; strip column 256 is yaw 0.
    col_index = (np.arange(cols) + 0.5) / supersample
    u = 256.0 + strip_px_per_turn * (col_index - bias) / columns
    blend_cols = min(cols, blend * supersample)
    t_blend = ((np.arange(blend_cols) + 0.5) / max(1, blend_cols)) if blend_cols else None
    for r in range(nrows):
        k = kinds[r]
        if k == "upper":
            out[r, :] = upper_word
        elif k == "lower":
            out[r, :] = lower_word
        elif k == "black":
            out[r, :] = 0x8000
        else:
            row_idx = indices[r]
            words = _sky_row_words(info, tile_stack, cells, lower_cell_word, tint_word, row_idx, u)
            if blend_cols:
                alt = _sky_row_words(info, tile_stack, cells, lower_cell_word, tint_word, row_idx,
                                     u[-blend_cols:] - strip_px_per_turn)
                words[-blend_cols:] = _mix_words(words[-blend_cols:], alt, t_blend)
            out[r, :] = words
    feature_scale = (strip_px_per_turn / (2.0 * math.pi)) / (256.0 * 500.0 / 184.0)
    scroll_ratio = strip_px_per_turn / turn_pixels
    record = {
        "kind": kind, "rows": info["rows"], "columns": cols_tiles,
        "map_width": map_width, "span": info["span"], "step": info["step"],
        "turn_pixels": turn_pixels, "period": map_period,
        "strip_px_per_turn": round(strip_px_per_turn, 3),
        "scale_to_frame": bool(scale_to_frame),
        "seamless": seam_min < 0.5, "seam_blend": blend,
        "seam_mismatch": round(seam_min, 2), "seam_mismatch_max": round(seam_max, 2),
        "seam_angle_deg": round(-bias * 360.0 / columns, 1),
        "column_offset": int(bias),
        "offset": info["offset"], "sky_top": y,
        "upper_fill": upper, "lower_fill": lower,
        "horizontal_scale": round(feature_scale, 4),
        "feature_scale_ratio": round(feature_scale, 4),
        "scroll_rate_ratio": round(scroll_ratio, 4),
    }
    return out, record


def box_filter_rgb555(colour: np.ndarray, columns: int, rows: int, factor: int) -> np.ndarray:
    """Mean RGB555 of factor x factor blocks, 0 when at least half the samples are transparent."""
    if factor == 1:
        return colour
    seen = (colour != 0).reshape(rows, factor, columns, factor)
    count = seen.sum(axis=(1, 3))
    out = np.zeros((rows, columns), dtype=np.int64)
    for k in range(3):
        channel = ((colour >> (5 * k)) & 31).reshape(rows, factor, columns, factor)
        out |= np.rint((channel * seen).sum(axis=(1, 3)) / np.maximum(count, 1)).astype(np.int64) << (5 * k)
    return np.where(count * 2 >= factor * factor, out | 0x8000, 0).reshape(-1)


def choose_floor_tile_units(period_x: int, period_y: int) -> tuple[int, int]:
    """Smallest tile sizes (PS1 units per 64-dot tile) covering whole pattern periods.

    The VDP2 floor bitmap is 512 x 256 dots = 8 x 4 tiles.  A pattern whose tile
    period is (period_x, period_y) tiles repeats seamlessly when the 8 x 4 tiles
    cover an integer number of periods along both axes.  The search prefers a
    tile size closest to the arcade's 2,500 units (so most stages stay at 2,500).
    """
    def axis(period: int, span: int) -> int:
        best = None
        for k in range(1, 65):
            num = k * period * FLOOR_TILE_UNITS
            if num % span:
                continue
            units = num // span
            if not (1 <= units <= 8192):
                continue
            key = (abs(units - FLOOR_TILE_UNITS), units)
            if best is None or key < best[0]:
                best = (key, units)
        if best is None:
            raise ValueError(f"floor pattern period {period} does not fit 8 x 4 tiles")
        return best[1]
    return axis(period_x, 8), axis(period_y, 4)


def _axis_weights(count: int, start: float, step: float, period: int) -> np.ndarray:
    """Area-overlap weights of count equal output intervals over a periodic source axis."""
    weights = np.zeros((count, period), dtype=np.float64)
    for i in range(count):
        a = start + i * step
        b = a + step
        c0 = int(math.floor(a))
        c1 = int(math.floor(b - 1e-12))
        for c in range(c0, c1 + 1):
            lo = max(a, float(c))
            hi = min(b, float(c + 1))
            if hi > lo:
                weights[i, c % period] += hi - lo
    return weights


def resample_periodic_rgb555(pattern: np.ndarray, out_w: int, out_h: int,
                             start_x: float, start_y: float,
                             step_x: float, step_y: float) -> np.ndarray:
    """Area-average a periodic RGBA pattern into RGB555 words (0 where transparent).

    A dot is opaque when at least half of its area is opaque; the colour is the
    opaque-area mean, matching the PS1 floor bake's rule.
    """
    src_h, src_w = pattern.shape[:2]
    wx = _axis_weights(out_w, start_x, step_x, src_w)
    wy = _axis_weights(out_h, start_y, step_y, src_h)
    alpha = (pattern[..., 3] != 0).astype(np.float64)
    weight_sum = wy @ alpha @ wx.T
    opaque = weight_sum * 2.0 >= step_x * step_y - 1e-9
    words = np.zeros((out_h, out_w), dtype=np.int32)
    for k in range(3):
        channel = pattern[..., k].astype(np.float64) * alpha
        mean = (wy @ channel @ wx.T) / np.maximum(weight_sum, 1e-9)
        q = np.clip(np.floor(mean * 31.0 / 255.0 + 0.5), 0, 31).astype(np.int32)
        words |= q << (5 * k)
    return np.where(opaque, words | 0x8000, 0).astype(np.int32)


def _floor_tile_period(tiles: np.ndarray) -> tuple[int, int]:
    """Smallest tile period (x, y) of the 10 x 10 base-tile grid."""
    hashes = {}
    for r in range(FLOOR_TILES):
        for c in range(FLOOR_TILES):
            hashes[(r, c)] = tiles[r, c].tobytes()
    px = next((p for p in range(1, FLOOR_TILES + 1)
               if all(hashes[(r, c)] == hashes[(r, (c + p) % FLOOR_TILES)]
                      for r in range(FLOOR_TILES) for c in range(FLOOR_TILES))), FLOOR_TILES)
    py = next((p for p in range(1, FLOOR_TILES + 1)
               if all(hashes[(r, c)] == hashes[((r + p) % FLOOR_TILES, c)]
                      for r in range(FLOOR_TILES) for c in range(FLOOR_TILES))), FLOOR_TILES)
    return px, py


def arcade_floor_bitmap(arc, vram, number: int) -> tuple[bytes, list[int], bool, dict]:
    """The 512 x 256 floor bitmap from the arcade 10 x 10 base tile entries.

    The arcade draws most floor tiles from their 64 x 64 tile entry and only the
    nearest few from the four 64 x 64 quarter-tile entries (the 128 x 128 fine
    pattern).  The VDP2 bitmap has 64 dots per tile, so the base entries are used
    directly (one texel per dot at 2,500 units, no 2 x 2 downsample).  For stages
    whose 10 x 10 pattern is not periodic at 8 x 4 tiles (8 and 10) the tile size
    is adjusted per axis so the bitmap covers whole pattern periods without a cut.
    """
    from build_stage_packs import FLOOR_W, FLOOR_H
    pointer, _ = arc.prog_values("<II", arcade.FLOOR_DESCRIPTORS + 8 * number)
    descriptor = arc.prog(pointer, arcade.FLOOR_DESCRIPTOR_BYTES)
    if struct.unpack_from("<I", descriptor, 0)[0] != 0x80:
        raise ValueError(f"stage {number}: no floor descriptor")
    tiles = np.zeros((FLOOR_TILES, FLOOR_TILES, 64, 64, 4), dtype=np.uint8)
    cache = {}
    for row in range(FLOOR_TILES):
        for col in range(FLOOR_TILES):
            w0, w1 = struct.unpack_from("<II", descriptor, 4 + 8 * (FLOOR_TILES * row + col))
            key = (w0, w1)
            if key not in cache:
                cache[key] = arcade._floor_tile(vram, w0, w1, w0)
            tiles[row, col] = cache[key]
    pattern = tiles.transpose(0, 2, 1, 3, 4).reshape(FLOOR_TILES * 64, FLOOR_TILES * 64, 4)
    period_x, period_y = _floor_tile_period(tiles)
    units_x, units_y = choose_floor_tile_units(period_x, period_y)
    step_x, step_y = units_x / FLOOR_TILE_UNITS, units_y / FLOOR_TILE_UNITS
    if units_x == FLOOR_TILE_UNITS and units_y == FLOOR_TILE_UNITS:
        ys = (5 * 64 + np.arange(FLOOR_H)) % (FLOOR_TILES * 64)
        xs = (5 * 64 + np.arange(FLOOR_W)) % (FLOOR_TILES * 64)
        src = pattern[ys][:, xs]
        alpha = src[..., 3] != 0
        rgb = src[..., :3].astype(np.int32)
        q = (rgb * 31 + 127) // 255
        words = np.where(alpha, 0x8000 | q[..., 0] | (q[..., 1] << 5) | (q[..., 2] << 10), 0).astype(np.int32)
    else:
        words = resample_periodic_rgb555(pattern, FLOOR_W, FLOOR_H, 5 * 64.0, 5 * 64.0, step_x, step_y)
    covered_x = FLOOR_W // FLOOR_TILE * step_x
    covered_y = FLOOR_H // FLOOR_TILE * step_y
    cut = not (abs(covered_x / period_x - round(covered_x / period_x)) < 1e-9 and
               abs(covered_y / period_y - round(covered_y / period_y)) < 1e-9)
    uniq, inv = np.unique(words.reshape(-1), return_inverse=True)
    lookup = np.zeros(len(uniq), dtype=np.uint8)
    ordered = []
    for j, w in enumerate(uniq):
        if int(w) != 0:
            if len(ordered) >= 255:
                raise ValueError(f"stage {number}: floor exceeds 255 colours ({len(ordered) + 1})")
            ordered.append(int(w))
            lookup[j] = len(ordered)
    indices = lookup[inv].reshape(FLOOR_H, FLOOR_W)
    palette = [0] + ordered + [0] * (255 - len(ordered))
    kind, shade, extra = struct.unpack_from("<hhh", descriptor, arcade.FLOOR_KIND)
    return indices.tobytes(), palette, cut, {
        "tiles": len(cache), "colours": len(ordered), "pattern_cut": bool(cut),
        "transparent": int((indices == 0).sum()), "kind": kind, "shade": shade,
        "fade": arcade.FLOOR_FADE, "extra": extra,
        "tile_size": arcade.FLOOR_TILE_UNITS,
        "tile_units_x": units_x, "tile_units_y": units_y,
        "tile_source": "base", "pattern_period": [period_x, period_y],
        "pattern_tiles_covered": [round(covered_x, 3), round(covered_y, 3)],
        "texels_per_dot": [round(step_x, 4), round(step_y, 4)],
    }
