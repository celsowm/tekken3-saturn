#!/usr/bin/env python3
"""Extract the private Team Battle recovery shares from the USA executable."""
import hashlib
import json
from pathlib import Path
import struct
import sys
from extract_psx_ai_tables import window_bytes

exe, layout, output = map(Path, sys.argv[1:])
raw = exe.read_bytes()
block = json.loads(layout.read_text())["blocks"]["exe"]
if hashlib.sha256(raw[0x800:]).hexdigest() != block["sha256"]:
    raise SystemExit("USA executable does not match the release layout")
values = struct.unpack("<8i", window_bytes(raw, block["segments"], 0x80022818, 32))
if any(value < 0 or value > 256 for value in values):
    raise SystemExit("invalid recovery table")
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text("#define T3_TEAM_RECOVERY_VALUES " + ",".join(map(str, values)) + "\n")
