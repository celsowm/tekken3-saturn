#!/usr/bin/env python3
"""Pack private arcade STGnn.BIN stage blobs into a 4 MiB RAM-cart image (CART.BIN).

The layout follows the TTT-style cart arena (base 0x22400000 on the Saturn's
expansion RAM cartridge, header + per-stage offsets/sizes).  The image is big-endian
because the SH-2 reads the cart directly.  No retail data is shipped with this tool.

Header (2,048 bytes):
  0x00  magic 'T3S1'
  0x04  version 1
  0x08  stage count
  0x0C  header bytes (2,048)
  0x10  total bytes used
  0x14  CRC32 of the packed stage bytes, for cache identity
  0x18..0x1F reserved zero on disc
  0x20  count entries of 16 bytes: stage u32, offset u32, size u32, flags u32 (0)
Stages follow at 4-byte aligned offsets (the stage files are sector aligned).
"""
from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path

MAGIC = b"T3S1"
VERSION = 1
CART_BYTES = 4 * 1024 * 1024
HEADER_BYTES = 2048
ENTRY_BYTES = 16
ENTRIES_AT = 0x20
MAX_STAGES = 13
# Stage 7 has no home character in the USA roster (and no PS1 control pack); it is
# left out by default so the reachable 12-stage set fits a 4 MiB cart.
UNREACHABLE_STAGES = {7}


def build_image(input_dir: Path, output: Path, cart_bytes: int = CART_BYTES,
                stages: list[int] | None = None, include_unreachable: bool = False,
                trim: bool = False) -> dict:
    files = {}
    wanted = set(stages) if stages is not None else set(range(MAX_STAGES))
    if any(stage < 0 or stage >= MAX_STAGES for stage in wanted):
        raise ValueError("stage number outside 0..12")
    for stage in range(MAX_STAGES):
        if stage not in wanted:
            continue
        if stages is None and stage in UNREACHABLE_STAGES and not include_unreachable:
            continue
        path = input_dir / f"STG{stage:02}.BIN"
        if path.exists():
            files[stage] = path.read_bytes()
        elif stages is not None:
            raise ValueError(f"missing requested stage: {path.name}")
    if not files:
        raise ValueError(f"{input_dir}: no STG00..STG12.BIN files found")
    header = bytearray(HEADER_BYTES)
    entries = []
    offset = HEADER_BYTES
    body = bytearray()
    for stage in sorted(files):
        data = files[stage]
        offset = (offset + 3) & ~3
        if offset + len(data) > cart_bytes:
            raise ValueError(f"stage {stage}: {len(data)} bytes do not fit the "
                             f"{cart_bytes}-byte cart at offset {offset}")
        if offset > len(header) + len(body):
            body += bytes(offset - len(header) - len(body))
        entries.append((stage, offset, len(data), 0))
        body += data
        offset += len(data)
    if len(entries) > MAX_STAGES:
        raise ValueError("too many stages for the cart header")
    total = offset
    struct.pack_into(">4sIIII", header, 0, MAGIC, VERSION, len(entries), HEADER_BYTES, total)
    struct.pack_into(">I", header, 0x14, zlib.crc32(body))
    for i, (stage, at, size, flags) in enumerate(entries):
        struct.pack_into(">IIII", header, ENTRIES_AT + i * ENTRY_BYTES, stage, at, size, flags)
    image = bytes(header) + bytes(body)
    if len(image) > cart_bytes:
        raise ValueError("cart image overflow")
    if trim:
        image = image[:total]
    elif len(image) < cart_bytes:
        image += bytes(cart_bytes - len(image))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(image)
    return {"stages": [{"stage": s, "offset": o, "size": z} for s, o, z, _ in entries],
            "total_bytes": total, "cart_bytes": cart_bytes, "output_bytes": len(image)}


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--input", type=Path, required=True, help="directory with STGnn.BIN files")
    p.add_argument("--output", type=Path, required=True, help="CART.BIN output path")
    p.add_argument("--size", type=int, default=CART_BYTES, help="cart capacity in bytes (4 MiB)")
    p.add_argument("--stages", default="", help="comma-separated stages to pack (default: all reachable 0-12)")
    p.add_argument("--include-unreachable", action="store_true", help="also pack stage 7 if present")
    p.add_argument("--trim", action="store_true", help="write only header + stages (not padded to cart size)")
    a = p.parse_args()
    stages = [int(s) for s in a.stages.split(",") if s] if a.stages else None
    info = build_image(a.input, a.output, a.size, stages, a.include_unreachable, a.trim)
    print(f"{a.output}: {len(info['stages'])} stages, {info['total_bytes']} bytes used of {info['cart_bytes']}")
    for e in info["stages"]:
        print(f"  stage {e['stage']:2}: offset {e['offset']:7} size {e['size']:6}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
