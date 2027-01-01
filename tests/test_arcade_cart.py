"""Synthetic tests for the arcade stage cart image (scripts/build_arcade_cart.py); no game data."""
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import build_arcade_cart as cart


class ArcadeCartTests(unittest.TestCase):
    def test_pack_header_offsets_and_payload(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / 'stages'
            src.mkdir()
            data = {0: bytes(range(256)) * 8, 5: b'\xaa' * 4096, 12: b'\x55' * 2048}
            for stage, blob in data.items():
                (src / f'STG{stage:02}.BIN').write_bytes(blob)
            out = root / 'CART.BIN'
            info = cart.build_image(src, out, cart_bytes=65536)
            image = out.read_bytes()
            self.assertEqual(len(image), 65536)
            self.assertEqual(struct.unpack_from('>4sIIII', image, 0),
                             (b'T3S1', 1, 3, 2048, info['total_bytes']))
            self.assertEqual([e['stage'] for e in info['stages']], [0, 5, 12])
            self.assertEqual(struct.unpack_from('>III', image, 0x14),
                             (zlib.crc32(image[2048:info['total_bytes']]), 0, 0))
            for i, entry in enumerate(info['stages']):
                stage, offset, size, flags = struct.unpack_from('>IIII', image, 0x20 + i * 16)
                self.assertEqual((stage, offset, size, flags),
                                 (entry['stage'], entry['offset'], entry['size'], 0))
                self.assertEqual(offset % 4, 0)
                self.assertGreaterEqual(offset, 2048)
                self.assertEqual(image[offset:offset + size], data[stage])

    def test_rejects_overflow_and_empty_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / 'stages'
            src.mkdir()
            with self.assertRaises(ValueError):
                cart.build_image(src, root / 'CART.BIN')
            (src / 'STG00.BIN').write_bytes(b'x' * 4096)
            with self.assertRaisesRegex(ValueError, 'STG01.BIN'):
                cart.build_image(src, root / 'CART.BIN', stages=[0, 1])
            with self.assertRaises(ValueError):
                cart.build_image(src, root / 'CART.BIN', stages=[13])
            with self.assertRaises(ValueError):
                cart.build_image(src, root / 'CART.BIN', cart_bytes=2048 + 2048)


if __name__ == '__main__':
    unittest.main()
