"""Synthetic tests for the arcade stage bake (scripts/arcade_raycast.py); no game data."""
import sys
from pathlib import Path
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import arcade_raycast as ar
import arcade


class ArcadeBakeTests(unittest.TestCase):
    def test_sky_cells_keep_tint_and_lower_fill_colours(self):
        info = {"columns": 1, "map_width": 4}
        tiles = np.full((1, 1, 64, 64), 0x801f, dtype=np.int32)
        cells = np.frombuffer(b"0td1", dtype=np.uint8)
        words = ar._sky_row_words(info, tiles, cells, 0x83e0, 0xfc00, 0,
                                  np.arange(4) * 64)
        np.testing.assert_array_equal(words, [0x801f, 0xfc00, 0x83e0, 0x801f])

    def test_linear_to_rgb555_round_trips_rgb555(self):
        for r, g, b in ((0, 0, 0), (31, 31, 31), (1, 17, 30), (20, 7, 12)):
            c8 = np.array([[(c << 3) | (c >> 2) for c in (r, g, b)]], dtype=np.uint8)
            linear = ar.LINEAR_LUT[c8.astype(np.int32)]
            self.assertEqual(int(ar.linear_to_rgb555(linear)[0]), 0x8000 | r | (g << 5) | (b << 10))
        self.assertEqual(ar.rgb8_to_rgb555((255, 0, 0)), 0x801f)
        self.assertEqual(ar.rgb8_to_rgb555((0, 0, 0)), 0x8000)

    def test_periodic_strip_keeps_a_clean_period_and_blends_a_seam(self):
        columns = 64 * 3 + 8
        picture = np.zeros((2, columns, 4), dtype=np.uint8)
        picture[:, :, 0] = np.arange(columns, dtype=np.uint8)[None, :]
        picture[:, :, 3] = 255
        clean = ar.periodic_strip(picture, 64, 0)
        self.assertEqual(clean.shape, (2, 64, 3))
        self.assertEqual(int(clean[0, 63, 0]), 63)
        blended = ar.periodic_strip(picture, 64, 16)
        self.assertTrue(np.array_equal(blended[:, :48], clean[:, :48]))
        # The last blended column is closer to the first column than the raw one was.
        self.assertLess(abs(blended[0, 63, 0] - clean[0, 0, 0]),
                        abs(clean[0, 63, 0] - clean[0, 0, 0]))


    def test_floor_tile_units_cover_whole_pattern_periods(self):
        self.assertEqual(ar.choose_floor_tile_units(1, 1), (2500, 2500))
        self.assertEqual(ar.choose_floor_tile_units(2, 2), (2500, 2500))
        self.assertEqual(ar.choose_floor_tile_units(2, 5), (2500, 3125))
        self.assertEqual(ar.choose_floor_tile_units(10, 10), (3125, 6250))

    def test_periodic_resample_keeps_a_constant_and_averages_area(self):
        pattern = np.zeros((64, 64, 4), dtype=np.uint8)
        pattern[..., 0] = 255
        pattern[..., 3] = 255
        words = ar.resample_periodic_rgb555(pattern, 16, 16, 0.0, 0.0, 4.0, 4.0)
        self.assertTrue((words == (0x8000 | 31)).all())
        # Half opaque, half transparent in a 2 x 1 block: a 1 x 1 dot over the
        # 2 x 1 area is opaque (half the area) with the opaque red mean.
        pattern = np.zeros((2, 2, 4), dtype=np.uint8)
        pattern[0, 0] = (255, 0, 0, 255)
        pattern[0, 1] = (0, 0, 0, 0)
        pattern[1, 0] = (255, 0, 0, 255)
        pattern[1, 1] = (0, 0, 0, 0)
        words = ar.resample_periodic_rgb555(pattern, 1, 1, 0.0, 0.0, 2.0, 2.0)
        self.assertEqual(int(words[0, 0]), 0x8000 | 31)
        pattern[1, 0] = (0, 0, 0, 0)
        words = ar.resample_periodic_rgb555(pattern, 1, 1, 0.0, 0.0, 2.0, 2.0)
        self.assertEqual(int(words[0, 0]), 0)

    def test_box_filter_rgb555_means_opaque_samples(self):
        red, blue = 0x8000 | 31, 0x8000 | (31 << 10)
        samples = np.array([red, blue, red, 0, red, blue, red, 0], dtype=np.int64)
        got = ar.box_filter_rgb555(samples, 2, 1, 2)
        self.assertEqual(int(got[0]), 0x8000 | 16 | (16 << 10))
        self.assertEqual(int(got[1]), red)
        self.assertEqual(int(ar.box_filter_rgb555(np.array([red, 0, 0, 0]), 1, 1, 2)[0]), 0)

    def _wall(self, reverse=False):
        """A white untextured wall at scene z = 1000, x in [-100, 100], y in [-100, 0]."""
        corners = []
        quad = [(-100, 0, 1000), (100, 0, 1000), (-100, -100, 1000), (100, -100, 1000)]
        for ids in ((0, 2, 1), (1, 2, 3)):
            for i in ids:
                x, y, z = quad[i]
                corners.append((arcade.UNTEXTURED, (x, y, z), 0, 0, (1.0, 1.0, 1.0)))
        if reverse:
            corners = [corners[i] for i in range(0, len(corners), 3)
                       for i in (0, 2, 1)]
        return corners

    def test_scene_placement_culling_and_cast(self):
        corners = self._wall()
        scene = ar.ArcadeScene(corners, None, columns=2048, rows=352, supersample=1)
        self.assertEqual(len(scene.tris), 2)
        colour, depth = scene.cast()
        hit = colour != 0
        self.assertTrue(hit.any())
        # The wall spans x +-1000 at z 10000: about +-32 columns around phi = 0.
        cols = np.nonzero(hit.any(axis=0))[0]
        self.assertTrue(set(cols) & set(range(0, 40)))
        self.assertTrue(set(cols) & set(range(2008, 2048)))
        # y from 50 (floor) to -900 above it: elevation tangent -0.115..0.085, rows about 268..210.
        rows = np.nonzero(hit.any(axis=1))[0]
        self.assertGreaterEqual(rows.min(), 200)
        self.assertLessEqual(rows.max(), 280)
        self.assertTrue((colour[hit] == (0x8000 | 31 | (31 << 5) | (31 << 10))).all())
        # The back side is culled: reversed winding leaves no triangles.
        back = ar.ArcadeScene(self._wall(reverse=True), None, columns=2048, rows=352, supersample=1)
        self.assertEqual(len(back.tris), 0)
        self.assertFalse((back.cast()[0] != 0).any())


if __name__ == '__main__':
    unittest.main()
