"""Convert the private cart warning artwork to a Saturn NBG0 RGB555 bitmap."""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image


def pack(path: Path) -> bytes:
    with Image.open(path) as image:
        screen = image.convert("RGB").resize((320, 224), Image.Resampling.LANCZOS)
    red, green, blue = np.asarray(screen, dtype=np.uint16).transpose(2, 0, 1) >> 3
    bitmap = np.zeros((224, 512), dtype=">u2")
    bitmap[:, :320] = 0x8000 | red | (green << 5) | (blue << 10)
    return bitmap.tobytes()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(pack(args.image))
