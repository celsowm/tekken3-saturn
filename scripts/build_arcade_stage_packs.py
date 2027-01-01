#!/usr/bin/env python3
"""Convert the private Namco System 12 arcade stages 0-12 into STGnn.BIN disc files.

The input is the user's own MAME `tekken3` ROM set (a directory of the chips or a zip).
No retail data is shipped with this tool.  The decoder is Tekken3Remake's
tools/remake_import/arcade.py; scripts/arcade_raycast.py bakes its scene, sky and floor
into the same 2048 x 352 VDP2 cell cylinder and 512 x 256 RBG0 floor bitmap as the
PlayStation stage packs (scripts/build_stage_packs.py).  Format version 5 adds the
per-axis floor tile units, the source flag and the panorama column offset.
See src/game/stage_format.h.

The PlayStation stage metadata (fighter drop-shadow colour, spotlight floor brightness
and True Ogre floor level) stays the game's own when --source is given; the arcade art
only replaces the stage layers.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ProcessPoolExecutor
import hashlib
import json
from pathlib import Path
import struct
import sys
import time
import zipfile
import zlib

import numpy as np

import arcade_raycast as ar
import arcade
import build_stage_packs as bp
from stage_cells import cell_picture

ROOT = Path(__file__).resolve().parents[1]
STAGES = tuple(range(arcade.STAGES))
# The program ROM pairs seen in MAME's tekken3 sets.  The World E1 pair is the one
# Tekken3Remake's arcade.py documents; the TET1 pair carries the same tables at the
# addresses arcade.py reads (all 13 stages decode and match its stage/sky/floor tables).
PROGRAM_PAIRS = (
    ("World E1", (("tet2vere1.2e", 0x7DED5461), ("tet2vere1.2j", 0x25C96E1E))),
    ("World TET1", (("tet1vere.2e", 0x8B01113B), ("tet1vere.2j", 0xDF4C96FB))),
)
BANK_CHIPS = arcade.BANK_CHIPS
FLOOR_TILE_UNITS = 2500
# Typical fight camera: horizontal distance from the fighters' midpoint, and the 4:3
# frame's horizontal half-angle at H = 500 (used only for the manifest's error estimate).
CAMERA_DISTANCE = 5578.0
FRAME_HALF_ANGLE = np.arctan(184.0 / 500.0)


class ArcadeSetError(Exception):
    pass


class _DirArchive:
    """Just enough of a ZipFile for the chip reader: names and CRCs of a directory."""

    def __init__(self, path: Path):
        self.path = path
        self._files = {p.name: p for p in sorted(path.iterdir()) if p.is_file()}
        self._crc: dict[str, int] = {}

    def crc(self, name: str) -> int | None:
        if name not in self._files:
            return None
        if name not in self._crc:
            self._crc[name] = zlib.crc32(self._files[name].read_bytes())
        return self._crc[name]

    def read(self, name: str) -> bytes:
        return self._files[name].read_bytes()


class _ZipArchive:
    def __init__(self, path: Path):
        self._zip = zipfile.ZipFile(path)
        self._infos = {}
        for info in self._zip.infolist():
            self._infos.setdefault(Path(info.filename).name, []).append(info)

    def close(self):
        self._zip.close()

    def crc(self, name: str) -> int | None:
        for info in self._infos.get(name, ()):
            return info.CRC
        return None

    def read(self, name: str) -> bytes:
        infos = self._infos.get(name, ())
        if not infos:
            raise ArcadeSetError(f"{name} is missing")
        data = self._zip.read(infos[0])
        if zlib.crc32(data) != infos[0].CRC:
            raise ArcadeSetError(f"{name}: damaged in the archive")
        return data


def _read_chip(archive, name: str, crc: int) -> bytes | None:
    if archive.crc(name) != crc:
        return None
    data = archive.read(name)
    if zlib.crc32(data) != crc:
        raise ArcadeSetError(f"{name}: damaged (CRC mismatch)")
    return data


def open_arcade_set(path: Path) -> tuple[arcade.ArcadeSet, str]:
    """Open a MAME tekken3 directory or zip; returns the set and its program revision name."""
    if path.is_dir():
        archive = _DirArchive(path)
        close = None
    elif path.is_file():
        archive = _ZipArchive(path)
        close = archive.close
    else:
        raise ArcadeSetError(f"{path}: not a ROM set file or directory")
    try:
        program_rom = None
        program_label = None
        for label, pair in PROGRAM_PAIRS:
            chips = [_read_chip(archive, n, c) for n, c in pair]
            if all(c is not None for c in chips):
                program_rom = arcade.interleave(*chips)
                program_label = label
                break
        if program_rom is None:
            names = ", ".join(f"{n} (CRC {c:08x})" for _, pair in PROGRAM_PAIRS for n, c in pair)
            raise ArcadeSetError(f"{path}: no supported tekken3 program ROM pair found; need one of: {names}")
        bank_chips = []
        for pair in BANK_CHIPS:
            chips = []
            for n, c in pair:
                data = _read_chip(archive, n, c)
                if data is None:
                    raise ArcadeSetError(f"{path}: missing bank chip {n} (CRC {c:08x})")
                chips.append(data)
            bank_chips.append(arcade.interleave(*chips))
        banked = b"".join(bank_chips)
    finally:
        if close is not None:
            close()
    program, _ = arcade.decompress(program_rom, arcade.PROGRAM_SOURCE)
    return arcade.ArcadeSet(program_rom, banked, program), program_label


_SETS: dict[str, tuple[arcade.ArcadeSet, str]] = {}


def get_set(path: Path) -> tuple[arcade.ArcadeSet, str]:
    key = str(path.resolve())
    if key not in _SETS:
        _SETS[key] = open_arcade_set(path)
    return _SETS[key]


def ps1_metadata(source: Path | None, stage: int, compare_dir: Path | None = None) -> dict | None:
    """The PlayStation stage's own shadow and floor-light metadata (the game's rules).

    Reads the private USA import when its stage ARC and executable are present; otherwise
    an existing PS1 STGnn.json manifest; otherwise returns None (defaults are used).
    """
    if source is not None:
        exe_path = source / "SLUS_004.02"
        arc_path = source / "raw" / f"{36 + stage:03}.bin"
        if exe_path.exists() and arc_path.exists():
            exe = exe_path.read_bytes()
            if hashlib.sha256(exe).hexdigest() != bp.US_EXE_SHA:
                raise ValueError("stage metadata requires the qualified USA executable")
            height, shadow = bp.stage_metadata(exe, stage)
            arc_bytes = arc_path.read_bytes()
            _vram, descriptor, tims = bp.read_arc(arc_bytes)
            kind = bp.floor_kind(descriptor)
            level = bp.spot_level(kind)
            shading = struct.unpack_from("<h", descriptor, 0x326)[0]
            ogre_level = 128 if kind else bp.spot_level(
                2, bp.OGRE_CLAMP_DIM if stage == bp.OGRE_DIM_STAGE else bp.OGRE_CLAMP)
            return {"panorama_height": height, "shadow": tuple(shadow), "floor_kind": kind,
                    "floor_shading": shading, "floor_level": level, "ogre_level": ogre_level,
                    "tims": tims, "source": "usa-ps1"}
    if compare_dir is not None:
        path = compare_dir / f"STG{stage:02}.json"
        if path.exists():
            try:
                old = json.loads(path.read_text())
                if old.get("stage") == stage and "shadow" in old and "floor_kind" in old:
                    return {"panorama_height": old.get("panorama_height", 0),
                            "shadow": tuple(old["shadow"]), "floor_kind": old["floor_kind"],
                            "floor_shading": old.get("floor_shading", 0),
                            "floor_level": old.get("floor_level", 128),
                            "ogre_level": old.get("ogre_level", 128),
                            "source": "ps1-manifest"}
            except (ValueError, KeyError):
                pass
    return None


def scene_animation_info(arc: arcade.ArcadeSet, vram, corners, stage: int):
    """The animated atlas rectangle of stages 6 and 12 (the initial atlas frame is baked)."""
    if stage not in arcade.TEXTURE_CYCLE_TARGET:
        return None
    packed, _ = arcade.scene_mesh(vram, corners)
    animation, _frames = arcade.scene_animation(arc, vram, packed, stage)
    return {"rect": animation["rect"], "frames": animation["frames"], "period": animation["period"]}


def bake_stage(arc: arcade.ArcadeSet, program_label: str, stage: int, output: Path,
               source: Path | None, supersample: int, seam_blend: int,
               compare_dir: Path | None = None, scale_to_frame: bool = True) -> dict:
    started = time.monotonic()
    category = arc.prog_values("<i", arcade.STAGE_CATEGORY + 4 * stage)[0]
    files = arc.category(category)
    extra = [arc.category(arcade.EXTRA_TIMS[stage])[0]] if stage in arcade.EXTRA_TIMS else []
    vram = arcade.stage_vram(files, extra)
    cell, corners = arcade.scene_corners(files[0], stage)
    y_scale = arcade.SCENE_Y_SCALE_STAGE3 if stage == 3 else arcade.SCENE_Y_SCALE
    props = []
    prop_scene_corners = []
    if stage in arcade.PROPS:
        prop_category, count, kind_name = arcade.PROPS[stage]
        prop_files = arc.category(prop_category)
        for k in range(count):
            prop_corners = arcade.prop_corners(prop_files[1 + k], f"stage {stage} prop {k}")
            # The carousel is visible during the fight, so bake it at its round-start pose.
            # The helicopter is only shown after round end/replays in the arcade; keep it out
            # of the fight cylinder rather than showing it when the arcade hides it.
            baked = kind_name == "carousel" and k < len(ar.CAROUSEL_START_POSITIONS)
            if baked:
                prop_scene_corners += ar.prop_pose_corners(
                    prop_corners, ar.CAROUSEL_START_POSITIONS[k], ar.CAROUSEL_START_ANGLES[k], kind_name)
            props.append({"kind": kind_name, "index": k, "corners": len(prop_corners),
                          "baked": baked,
                          "reason": None if baked else "hidden during fight in the arcade"})
    animation = scene_animation_info(arc, vram, corners, stage)
    scene_vram = vram
    if stage in arcade.TEXTURE_CYCLE_TARGET:
        # The arcade's animated atlas block shows its uploaded placeholder until the first
        # copy four frames in; bake frame 0 (the first source rectangle) instead of it.
        tx, ty = arcade.TEXTURE_CYCLE_TARGET[stage]
        tw, th = arcade.TEXTURE_CYCLE_SIZE
        sx, _, sy, _ = arc.prog_values("<4H", arcade.TEXTURE_CYCLE)
        scene_vram = vram.copy()
        scene_vram.move_image(sx, sy, tw, th, tx, ty)
        if animation is not None:
            animation = {**animation, "baked_frame": 0, "static": True}

    # Scene + sky cylinder (with the carousel's static pose baked in when present).
    scene_corners = corners + prop_scene_corners
    scene = ar.ArcadeScene(scene_corners, scene_vram, y_scale=y_scale, supersample=supersample)
    scene_colour, depth = scene.cast()
    sky, sky_record = ar.sky_cylinder(arc, vram, stage, supersample=supersample,
                                      blend_seam=seam_blend, scale_to_frame=scale_to_frame)
    # The sky record's column offset places the cylinder wrap behind the default view;
    # rotate the scene cast by the same number of columns so both stay in world alignment.
    bias = int(sky_record.get("column_offset", 0))
    if bias:
        scene_colour = np.roll(scene_colour, bias * supersample, axis=1)
    combined = np.where(scene_colour != 0, scene_colour, sky)
    if supersample > 1:
        combined = ar.box_filter_rgb555(combined, ar.COLUMNS, ar.ROWS, supersample).reshape(ar.ROWS, ar.COLUMNS)
    opaque = combined != 0
    cells = cell_picture(combined, ar.COLUMNS, ar.ROWS, bp.MAX_CHARS)
    merged_cells = max(0, cells["unique"] - bp.MAX_CHARS)

    hit_mask = np.isfinite(depth)
    hit_fraction = float(hit_mask.mean())
    if hit_mask.any():
        d = depth[hit_mask]
        depth_harmonic = float(1.0 / np.mean(1.0 / d))
        p10, p50, p90 = (float(x) for x in np.percentile(d, [10, 50, 90]))
    else:
        depth_harmonic, p10, p50, p90 = 1.0, 0.0, 0.0, 0.0
    # The virtual box half-width approximates the scene's distance from the midpoint.
    # A square box wall's radius is R / max(|sin|, |cos|), whose average over directions
    # is R * pi / (2 sqrt(2)) = 1.11 R, so R = 0.9 * harmonic depth matches the average
    # scene radius; it is never below the 10 x 10 arcade floor's 12,500-unit half-extent.
    floor_half = FLOOR_TILE_UNITS * arcade.FLOOR_TILES // 2
    # src/game/stage_backdrop.c accepts a box half-width up to 16,000 PS1 units.
    box_half = int(round(depth_harmonic * 0.9))
    box_half = max(floor_half, min(16000, box_half))
    edge_perp = CAMERA_DISTANCE * float(np.sin(FRAME_HALF_ANGLE))
    sky_edge_deg = float(np.degrees(np.arctan(edge_perp / box_half)))
    scene_edge_deg = float(np.degrees(np.arctan(edge_perp * (1.0 / box_half - 1.0 / depth_harmonic))))

    # Floor bitmap and the PS1 game's floor-light metadata.
    floor, floor_palette, cut, floor_meta = ar.arcade_floor_bitmap(arc, vram, stage)
    ps1 = ps1_metadata(source, stage, compare_dir)
    if ps1 is not None:
        shadow = ps1["shadow"]
        level = ps1["floor_level"]
        ogre_level = ps1["ogre_level"]
        floor_palette = [floor_palette[0]] + [bp.scale_colour(c, level) for c in floor_palette[1:]]
        metadata_source = ps1["source"]
    else:
        shadow = (0, 0, 0)
        level = 128
        ogre_level = 128
        metadata_source = "defaults"
    back = 0x8000
    version = int(bp.FORMAT["ARCADE_VERSION"])
    payload = bp.pack_cells(stage, box_half, back, bp.rgb555(*shadow), ogre_level, floor_palette, floor, cells,
                            version=version, floor_tile_units=floor_meta["tile_units_x"],
                            source=int(bp.FORMAT["SOURCE_ARCADE"]),
                            floor_tile_units_y=floor_meta["tile_units_y"],
                            column_offset=int(sky_record.get("column_offset", 0)))
    (output / f"STG{stage:02}.BIN").write_bytes(payload)

    # Compare against an existing PS1 v4 bake manifest, if one is present.
    comparison = None
    if compare_dir is not None:
        path = compare_dir / f"STG{stage:02}.json"
        if path.exists():
            try:
                old = json.loads(path.read_text())
                if old.get("stage") == stage and "cylinder" in old:
                    comparison = {
                        "characters": old["cylinder"].get("characters"),
                        "unique_cells": old["cylinder"].get("unique_cells"),
                        "rms_error": old["cylinder"].get("rms_error"),
                        "floor_colours": old.get("floor_colours"),
                        "floor_pattern_cut": old.get("floor_pattern_cut"),
                        "file_bytes": old.get("output_bytes"),
                        "panorama_half": old.get("panorama_half"),
                    }
            except (ValueError, KeyError):
                comparison = None

    manifest = {
        "stage": stage,
        "source": "arcade",
        "program_rom": program_label,
        "category": category,
        "cell": cell,
        "scene_corners": len(corners),
        "scene_prop_corners": len(prop_scene_corners),
        "scene_triangles_kept": len(scene.tris),
        "scene_y_scale": y_scale,
        "props": props or None,
        "scene_animation": animation,
        "cylinder": {
            "supersample": supersample,
            "characters": len(cells["chars"]),
            "unique_cells": cells["unique"],
            "merged_cells": merged_cells,
            "rms_error": round(cells["rms"], 3),
            "top_row_opaque": round(float(opaque[0].mean()), 3),
            "bottom_row_opaque": round(float(opaque[-1].mean()), 3),
            "opaque": round(float(opaque.mean()), 3),
            "scene_hit_fraction": round(hit_fraction, 3),
            "scene_depth_harmonic": round(depth_harmonic, 1),
            "scene_depth_p10_p50_p90": [round(p10, 1), round(p50, 1), round(p90, 1)],
            "box_half": box_half,
            "box_half_method": "0.9 * scene_hit_harmonic_depth, clamped to the floor half-extent and the 16,000 backdrop limit",
            "sky_edge_error_deg": round(sky_edge_deg, 2),
            "scene_edge_error_deg": round(scene_edge_deg, 2),
        },
        "sky": sky_record,
        "floor": {**floor_meta, "floor_colours": floor_meta["colours"],
                  "floor_pattern_cut": bool(cut),
                  "tile_units": floor_meta["tile_units_x"],
                  "floor_level": level},
        "metadata_source": metadata_source,
        "shadow": list(shadow),
        "ogre_level": ogre_level,
        "back": back,
        "version": version,
        "output_sha256": hashlib.sha256(payload).hexdigest(),
        "output_bytes": len(payload),
        "ps1_comparison": comparison,
        "bake_seconds": round(time.monotonic() - started, 1),
    }
    (output / f"STG{stage:02}.json").write_text(json.dumps(manifest, indent=2) + "\n")
    preview(output, stage, cells["picture"], floor, floor_palette)
    return manifest


def preview(output: Path, stage: int, picture: np.ndarray, floor: bytes, floor_palette: list[int]):
    try:
        from PIL import Image
    except ImportError:
        return

    def rgb555(c: int):
        return tuple(((c >> (5 * k)) & 31) * 255 // 31 for k in range(3))

    Image.fromarray((picture * 255 // 31).astype("uint8"), "RGB").save(output / f"panorama{stage:02}.png")
    im = Image.new("RGB", (bp.FLOOR_W, bp.FLOOR_H))
    im.putdata([rgb555(floor_palette[i]) for i in floor])
    im.save(output / f"floor{stage:02}.png")


def contact_sheet(output: Path, stages: list[int]):
    from PIL import Image
    row = ar.ROWS + 8
    sheet = Image.new("RGB", (ar.COLUMNS + bp.FLOOR_W // 2 + 8, row * len(stages)), (255, 0, 255))
    for i, stage in enumerate(stages):
        sheet.paste(Image.open(output / f"panorama{stage:02}.png"), (0, i * row))
        floor = Image.open(output / f"floor{stage:02}.png").resize((bp.FLOOR_W // 2, bp.FLOOR_H // 2))
        sheet.paste(floor, (ar.COLUMNS + 8, i * row))
    sheet.save(output / "contact.png")


def _task(args):
    roms, source, output, stage, supersample, seam_blend, compare_dir, scale_to_frame = args
    arc, program_label = get_set(Path(roms))
    return bake_stage(arc, program_label, stage, Path(output),
                      Path(source) if source else None, supersample, seam_blend,
                      Path(compare_dir) if compare_dir else None, scale_to_frame)


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--roms", type=Path, required=True, help="MAME tekken3 ROM set (directory or zip)")
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--stages", default=",".join(map(str, STAGES)))
    p.add_argument("--source", type=Path, help="private USA PS1 import for shadow/floor-light metadata")
    p.add_argument("--supersample", type=int, default=2)
    p.add_argument("--seam-blend", type=int, default=48)
    p.add_argument("--sky-scroll-match", action="store_true",
                   help="keep the old strip-px-per-turn scale (match scroll rate, not frame scale)")
    p.add_argument("--compare-dir", type=Path, help="directory of PS1 STGnn.json bakes to compare against")
    p.add_argument("--jobs", type=int, default=1)
    p.add_argument("--contact-sheet", action="store_true")
    a = p.parse_args()
    roms, output = a.roms.resolve(), a.output.resolve()
    source = a.source.resolve() if a.source else None
    compare_dir = a.compare_dir.resolve() if a.compare_dir else None
    output.mkdir(parents=True, exist_ok=True)
    stages = [int(s) for s in a.stages.split(",") if s]
    tasks = [(str(roms), str(source) if source else None, str(output), stage, a.supersample,
              a.seam_blend, str(compare_dir) if compare_dir else None,
              not a.sky_scroll_match) for stage in stages]
    if a.jobs > 1 and len(stages) > 1:
        with ProcessPoolExecutor(a.jobs) as pool:
            manifests = list(pool.map(_task, tasks))
    else:
        manifests = [_task(t) for t in tasks]
    if len(stages) > 1:
        (output / "stages.json").write_text(json.dumps(manifests, indent=2) + "\n")
    if a.contact_sheet:
        contact_sheet(output, stages)
    for m in manifests:
        c, f, sk = m["cylinder"], m["floor"], m["sky"]
        print(f"stage {m['stage']:2}: chars {c['characters']:4} unique {c['unique_cells']:4} merged {c['merged_cells']:4} rms {c['rms_error']:.3f} "
              f"hit {c['scene_hit_fraction']:.2f} box {c['box_half']:5} "
              f"sky_seam {sk.get('seam_mismatch', 0):.1f} blend {sk.get('seam_blend', 0):2} off {sk.get('column_offset', 0):4} "
              f"floor colours {f['floor_colours']:3} units {f['tile_units_x']}x{f['tile_units_y']} "
              f"cut {int(f['floor_pattern_cut'])} {m['output_bytes']} B {m['bake_seconds']} s")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
