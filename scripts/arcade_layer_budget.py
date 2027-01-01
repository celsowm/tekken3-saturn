#!/usr/bin/env python3
"""Measure the VDP2 VRAM/CRAM budget for a separate arcade sky/near NBG layer.

No retail data is embedded: `--roms` points at the user's MAME `tekken3` set and
`--bake-dir` at an arcade STGnn.json manifest directory.  The output is a table of the
current fight VRAM layout, free bytes, free CRAM banks, and what a native 4-bit sky
cell layer (one 8x8 cell per VDP2 character, 16-colour palettes) would need per stage.
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import build_arcade_stage_packs as arc_packs  # noqa: E402
import arcade  # noqa: E402

# VRAM map in src/saturn/stage_vdp2.c (bytes).
VRAM_BYTES = 512 * 1024
BANK = 128 * 1024
A_CHARS = 7680 * 32                 # T3_STAGE_MAX_CHARS * 32; A0/A1 below 0x3c000
PARAM_A, COEFF_A, LINE_SCROLL = 0x3c000, 0x3c200, 0x3d000
LINE_BYTES = 224 * 6 * 2
STRIP_BLANK = 0x3fc00               # row 255 of the 1024-dot strip (ball only)
PARTICLE_NAMES = 0x60000, 0x4000    # NBG1 additive layer names
PARTICLE_CHARS = 0x64080, 52 * 128  # T3_PARTICLE_CELLS = 52 cells
PANORAMA_NAMES = 0x68000, 0x10000   # NBG0 names, 2-word names, 2x1 pages x 2 planes
FLOOR_BITMAP = 0x40000, 0x20000     # RBG0 512x256 8-bit bitmap in B0


def vram_layout():
    a_end = max(A_CHARS, PARAM_A + 0x60, COEFF_A + 224 * 4, LINE_SCROLL + LINE_BYTES)
    a_free = STRIP_BLANK - a_end
    b1_ranges = [PARTICLE_NAMES, PARTICLE_CHARS, PANORAMA_NAMES]
    used = []
    for base, size in b1_ranges:
        used.append((base - 0x60000, base - 0x60000 + size))
    used.sort()
    cursor = 0
    free_regions = []
    for lo, hi in used:
        if lo > cursor:
            free_regions.append((cursor, lo))
        cursor = max(cursor, hi)
    if cursor < BANK:
        free_regions.append((cursor, BANK))
    b1_free = sum(hi - lo for lo, hi in free_regions)
    b1_free_regions = [(0x60000 + lo, hi - lo) for lo, hi in free_regions]
    return {
        "vram_bytes": VRAM_BYTES,
        "a_chars": A_CHARS,
        "a_tables_end": a_end,
        "a_free": a_free,
        "a_free_regions": [(a_end, a_free)],
        "b0_floor": FLOOR_BITMAP[1],
        "b0_free": BANK - FLOOR_BITMAP[1],
        "b1_used": [(0x60000 + lo, hi - lo) for lo, hi in used],
        "b1_free": b1_free,
        "b1_free_regions": b1_free_regions,
        "total_free": a_free + b1_free + (BANK - FLOOR_BITMAP[1]),
    }


def cram_layout():
    # Fight path: fighters use LUT4 (palette_count 0), effects banks 3-5, floor bank 6,
    # panorama bank 7; banks 0-2 are untouched.
    return {
        "banks": 8,
        "used": {"effects": [3, 4, 5], "floor": [6], "panorama": [7]},
        "free_banks": [0, 1, 2],
        "free_entries": 3 * 256,
        "free_16_colour_palettes": 3 * 16,
        "free_256_colour_palettes": 3,
    }


def sky_requirements(arc, vram, stage: int):
    info, _raw = arc_packs.ar._sky_info(arc, stage)
    if info["kind"] != "tiles":
        return {"kind": info["kind"], "cells": 0, "palettes": 0, "map_width_dots": 0,
                "unique_tiles": 0, "fill_cells": 0}
    tile_stack, cells = arc_packs.ar._sky_tiles(arc, vram, stage, info, _raw)
    # Unique 8x8 characters keyed by their 16-colour palette identity and 8x8 dots.
    tex, cluts, cell_map = _raw
    cols, rows, map_width = int(info["columns"]), int(info["rows"]), int(info["map_width"])
    words = arc.prog_values(f"<{rows * cols}H", tex)
    clut_ids = arc.prog_values(f"<{rows * cols}H", cluts)
    palettes = {}
    for row in range(rows):
        for tc in range(cols):
            k = row * cols + tc
            cid = clut_ids[k]
            if cid not in palettes:
                cx, cy = arcade.clut_xy(cid)
                palettes[cid] = tuple(int(v) for v in vram.clut(cx, cy, 16))
    chars = set()
    for row in range(rows):
        for tc in range(cols):
            k = row * cols + tc
            pal = palettes[clut_ids[k]]
            # Re-decode the RGBA tile to key characters by exact palette + texels.
            w = words[k]
            tsb = (w >> 8) & 0xF | ((w >> 12) & 1) << 4 | ((w >> 13) & 1) << 11
            u, v = 64 * (w & 3), 64 * ((w >> 2) & 3)
            img = arcade.page_picture(vram, clut_ids[k], tsb)[v:v + 64, u:u + 64]
            if arcade.SKY_FLIPPED_ROWS.get(stage) == row:
                img = img[::-1]
            for cy in range(8):
                for cx in range(8):
                    chars.add((pal, img[cy * 8:(cy + 1) * 8, cx * 8:(cx + 1) * 8].tobytes()))
    flat = [arcade.sky_cell(cells[i], True) for i in range(rows * map_width)]
    fills = sum(1 for c in flat if c in (arcade.SKY_FILL_LOWER, arcade.SKY_FILL_TINT))
    return {
        "kind": "tiles",
        "cells": len(chars),
        "char_bytes": len(chars) * 32,
        "palettes": len(palettes),
        "map_width_dots": map_width * 64,
        "map_height_dots": rows * 64,
        "unique_tiles": cols * rows,
        "fill_cells": fills,
    }


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--roms", type=Path, help="MAME tekken3 ROM set (directory or zip)")
    p.add_argument("--bake-dir", type=Path, help="arcade STGnn.json manifests (for panorama characters)")
    p.add_argument("--out", type=Path, help="write JSON here")
    a = p.parse_args()
    layout = {"vram": vram_layout(), "cram": cram_layout()}
    report = {"layout": layout, "stages": {}}
    print("VRAM:", json.dumps(layout["vram"], indent=2))
    print("CRAM:", json.dumps(layout["cram"], indent=2))
    if a.roms:
        arc, label = arc_packs.open_arcade_set(a.roms)
        for stage in range(arcade.STAGES):
            cat = arc.prog_values("<i", arcade.STAGE_CATEGORY + 4 * stage)[0]
            files = arc.category(cat)
            extra = [arc.category(arcade.EXTRA_TIMS[stage])[0]] if stage in arcade.EXTRA_TIMS else []
            vram = arcade.stage_vram(files, extra)
            req = sky_requirements(arc, vram, stage)
            pan_chars = None
            if a.bake_dir:
                manifest = a.bake_dir / f"STG{stage:02}.json"
                if manifest.exists():
                    m = json.loads(manifest.read_text())
                    pan_chars = m.get("cylinder", {}).get("characters")
            req["panorama_characters"] = pan_chars
            req["fits_free_vram"] = bool(req.get("char_bytes", 0) <= layout["vram"]["total_free"])
            req["fits_free_cram"] = bool(req.get("palettes", 0) <= layout["cram"]["free_16_colour_palettes"])
            req["map_fits_2x2_chars"] = bool(req.get("map_width_dots", 0) <= 4096)
            report["stages"][str(stage)] = req
            print(f"stage {stage:2}: {req}")
    if a.out:
        a.out.write_text(json.dumps(report, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
