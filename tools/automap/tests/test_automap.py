"""Run from tools/automap: python3 -m unittest discover tests"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import build_mod
import clean_style
from dc6 import Dc6, Frame, read_dc6, write_dc6

GRAY, TAN, PURPLE, RED, ORANGE = (150, 145, 140), (200, 145, 60), (150, 30, 160), (230, 40, 30), (240, 160, 30)


def make_palette():
    """A palette with an even spread of colors. Index 0 is transparent."""
    levels = (0, 40, 80, 120, 170, 230)
    colors = [(0, 0, 0)] + [(r, g, b) for r in levels for g in levels for b in levels] + [(v, v, v) for v in range(6, 240, 6)]
    colors += [c for ramp in clean_style.RAMPS.values() for c in ramp]
    return np.array((colors + [(255, 255, 255)] * 256)[:256], np.uint8)


def empty_icon(height=32, width=16):
    return np.zeros((height, width, 3), np.uint8), np.zeros((height, width), bool)


def wall_icon(color=GRAY):
    """A checkerboard wall that rises to the left, like the original icons."""
    rgb, mask = empty_icon()
    for x in range(12):
        for y in range(18 + x // 2, 25 + x // 2):
            if (x + y) % 2:
                rgb[y, x], mask[y, x] = color, True
    return rgb, mask


def waypoint_icon():
    rgb, mask = empty_icon()
    edge = clean_style.tile_diamond(32, 16)
    edge &= ~np.logical_and.reduce(clean_style._neighbors(edge))
    for y, x in zip(*np.nonzero(edge)):
        rgb[y, x] = ((30, 150, 90) if x < 8 else (60, 110, 220)) if y < 28 else ((170, 20, 20) if x < 8 else (200, 110, 20))
        mask[y, x] = True
    return rgb, mask


class Dc6Test(unittest.TestCase):
    def test_round_trip(self):
        rng = np.random.default_rng(1)
        frames = [Frame(np.where(rng.random((h, w)) < 0.5, rng.integers(1, 256, (h, w)), 0).astype(np.uint8), 3, -7, flip)
                  for h, w, flip in ((32, 16, 0), (16, 8, 1), (5, 300, 0), (1, 1, 0))]
        frames.append(Frame(np.zeros((32, 16), np.uint8)))
        frames.append(Frame(np.full((4, 256), 9, np.uint8)))
        result = read_dc6(write_dc6(Dc6(frames)))
        self.assertEqual(len(result.frames), len(frames))
        for before, after in zip(frames, result.frames):
            np.testing.assert_array_equal(before.pixels, after.pixels)
            self.assertEqual((before.offset_x, before.offset_y, before.flip), (after.offset_x, after.offset_y, after.flip))

    def test_known_bytes(self):
        """Rows are stored bottom-up, with 0x80 as the end of a row."""
        data = write_dc6(Dc6([Frame(np.array([[0, 5], [7, 0]], np.uint8))]))
        body = 24 + 4 + 32
        self.assertEqual(data[body:body + 6], bytes([1, 7, 0x80, 0x81, 1, 5]))

    def test_rejects_other_files(self):
        for data in (b"", b"\x00" * 64, write_dc6(Dc6([Frame(np.ones((4, 4), np.uint8))]))[:40]):
            with self.assertRaises(ValueError):
                read_dc6(data)


class CleanStyleTest(unittest.TestCase):
    def test_wall_becomes_solid_with_a_bright_top(self):
        for color in (GRAY, TAN):
            rgb, mask = clean_style.clean_icon(*wall_icon(color))
            tones = {tuple(int(v) for v in c) for c in rgb[mask]}
            self.assertEqual(tones, {clean_style.RAMPS["neutral"][1], clean_style.RAMPS["neutral"][2]})
            self.assertTrue(all(mask[21 + x // 2, x] and mask[22 + x // 2, x] for x in range(1, 11)))

    def test_sparse_ground_becomes_a_full_tile(self):
        rgb, mask = empty_icon()
        diamond = clean_style.tile_diamond(32, 16)
        mask[diamond] = (np.add(*np.indices((32, 16))) % 2 == 0)[diamond]
        for color, family in ((GRAY, "neutral"), ((30, 40, 160), "blue")):
            rgb[mask] = color
            out, filled = clean_style.clean_icon(rgb, mask)
            np.testing.assert_array_equal(filled, diamond)
            self.assertEqual(tuple(out[28, 8]), clean_style.GROUND[family])

    def test_ground_tiles_cover_the_map_without_gaps_or_overlap(self):
        cover = np.zeros((80, 160), int)
        diamond = clean_style.tile_diamond(8, 16)
        for i in range(-12, 20):
            for j in range(-12, 20):
                x, y = (i - j) * 8 + 72, (i + j) * 4
                if 0 <= x <= 144 and 0 <= y <= 72:
                    cover[y:y + 8, x:x + 16] += diamond
        self.assertTrue((cover[16:64, 24:136] == 1).all())

    def test_waypoint_is_replaced_and_walls_are_not(self):
        self.assertTrue(clean_style.is_waypoint(*waypoint_icon()))
        self.assertFalse(clean_style.is_waypoint(*wall_icon()))
        rgb, mask = clean_style.clean_icon(*waypoint_icon())
        self.assertIn(clean_style.WAYPOINT_COLORS["B"], {tuple(c) for c in rgb[mask]})

    def test_passage_is_green_and_door_is_orange(self):
        for colors, family in (((PURPLE, RED), "purple"), ((ORANGE, ORANGE), "orange")):
            rgb, mask = wall_icon()
            rgb[24:27, 2:7], rgb[27:30, 2:7], mask[24:30, 2:7] = colors[0], colors[1], True
            out, _ = clean_style.clean_icon(rgb, mask)
            self.assertIn(tuple(int(v) for v in out[26, 4]), clean_style.RAMPS[family])

    def test_detailed_icon_keeps_its_colors(self):
        rgb, mask = empty_icon()
        rgb[8:28, 3:13], mask[8:28, 3:13] = ORANGE, True
        out, outlined = clean_style.clean_icon(rgb, mask)
        np.testing.assert_array_equal(out[mask], rgb[mask])
        self.assertEqual(tuple(out[7, 5]), clean_style.OUTLINE)
        self.assertEqual(outlined.sum() - mask.sum(), 2 * (20 + 10))

    def test_empty_icon_stays_empty(self):
        self.assertFalse(clean_style.clean_icon(*empty_icon())[1].any())


class BuildModTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.source, self.output = Path(self.folder.name, "game"), Path(self.folder.name, "out")
        self.palette = make_palette()
        icons = [build_mod.to_palette(*icon, self.palette) for icon in (wall_icon(), waypoint_icon(), empty_icon())]
        icons.append(icons[0][14:, :12])  # a cropped frame
        self.sheet = Dc6([Frame(p) for p in icons])
        self.write("Data/Global/UI/Automap/MaxiMap.dc6", write_dc6(self.sheet))
        self.write("Data/Global/Palette/ACT1/Pal.dat", self.palette[:, ::-1].tobytes())

    def write(self, relative, data):
        path = self.source / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def built_sheet(self, **options):
        mod = build_mod.build(self.source, self.output, "CleanMap", **options)
        return read_dc6((mod / "CleanMap.mpq/data/global/ui/automap/MaxiMap.dc6").read_bytes())

    def test_builds_a_mod_folder(self):
        sheet = self.built_sheet()
        info = json.loads((self.output / "CleanMap/CleanMap.mpq/modinfo.json").read_text())
        self.assertEqual(info, {"name": "CleanMap", "savepath": "CleanMap/"})
        self.assertEqual([f.pixels.shape for f in sheet.frames], [f.pixels.shape for f in self.sheet.frames])
        self.assertFalse(np.array_equal(sheet.frames[0].pixels, self.sheet.frames[0].pixels))
        np.testing.assert_array_equal(sheet.frames[3].pixels, sheet.frames[0].pixels[14:, :12])

    def test_waypoint_only_changes_nothing_else(self):
        changed = [not np.array_equal(a.pixels, b.pixels) for a, b in zip(self.built_sheet(waypoint_only=True).frames, self.sheet.frames)]
        self.assertEqual(changed, [False, True, False, False])

    def test_reports_missing_files(self):
        with self.assertRaisesRegex(FileNotFoundError, "pal.dat"):
            build_mod.build(self.output, self.output, "CleanMap")


if __name__ == "__main__":
    unittest.main()
