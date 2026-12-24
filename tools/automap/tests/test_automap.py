"""Run from tools/automap: python3 -m unittest discover tests"""
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import automap_table
import build_mod
import clean_style
import markers
import objects_table
import parchment_style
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
    def test_wall_becomes_solid_with_a_bright_top_and_a_shadow(self):
        for color in (GRAY, TAN):
            rgb, mask = clean_style.clean_icon(*wall_icon(color))
            tones = {tuple(int(v) for v in c) for c in rgb[mask]}
            self.assertEqual(tones, {clean_style.RAMPS["neutral"][1], clean_style.RAMPS["neutral"][2], clean_style.OUTLINE})
            self.assertTrue(all(mask[21 + x // 2, x] and mask[22 + x // 2, x] for x in range(1, 11)))

    def test_ground_types_look_different(self):
        checker = np.add(*np.indices((32, 16))) % 2 == 0
        dots = np.zeros((32, 16), bool)
        dots[25::3, 2::4] = True
        diamond = clean_style.tile_diamond(32, 16)
        for pattern, color, expected in ((dots, GRAY, clean_style.DOTS), (checker, GRAY, clean_style.PAVED),
                                         (dots, (30, 40, 160), clean_style.WATER)):
            rgb, mask = empty_icon()
            mask[diamond] = pattern[diamond]
            rgb[mask] = color
            out, shown = clean_style.clean_icon(rgb, mask)
            self.assertEqual({tuple(int(v) for v in c) for c in out[shown]}, {expected})
            self.assertFalse(shown[~diamond].any())
            self.assertLess(shown[diamond].mean(), 0.6)  # the game shows through

    def test_river_bank_keeps_both_water_and_wall(self):
        rgb, mask = wall_icon()
        for y in range(26, 32):
            for x in range(4, 14):
                if (x + y) % 2:
                    rgb[y, x], mask[y, x] = (30, 40, 160), True
        out, shown = clean_style.clean_icon(rgb, mask)
        tones = {tuple(int(v) for v in c) for c in out[shown]}
        self.assertLessEqual({clean_style.WATER, clean_style.RAMPS["neutral"][1]}, tones)

    def test_ground_tiles_cover_the_map_without_gaps_or_overlap(self):
        cover = np.zeros((80, 160), int)
        diamond = clean_style.tile_diamond(8, 16)
        for i in range(-12, 20):
            for j in range(-12, 20):
                x, y = (i - j) * 8 + 72, (i + j) * 4
                if 0 <= x <= 144 and 0 <= y <= 72:
                    cover[y:y + 8, x:x + 16] += diamond
        self.assertTrue((cover[16:64, 24:136] == 1).all())

    def test_waypoint_icon_fits_both_sheets(self):
        for height, width in ((32, 16), (16, 8)):
            rgb, mask = clean_style.waypoint_icon(height, width)
            self.assertEqual(mask.shape, (height, width))
            self.assertIn(clean_style.WAYPOINT_COLORS["B"], {tuple(c) for c in rgb[mask]})

    def test_passage_is_green_and_door_is_orange(self):
        for colors, family in (((PURPLE, RED), "purple"), ((ORANGE, ORANGE), "orange")):
            rgb, mask = wall_icon()
            rgb[24:27, 2:7], rgb[27:30, 2:7], mask[24:30, 2:7] = colors[0], colors[1], True
            out, _ = clean_style.clean_icon(rgb, mask)
            self.assertIn(tuple(int(v) for v in out[26, 4]), clean_style.RAMPS[family])

    def test_drawing_is_brighter_and_outlined(self):
        rgb, mask = empty_icon()
        rgb[8:28, 3:13], mask[8:28, 3:13] = ORANGE, True
        out, outlined = clean_style.clean_icon(rgb, mask)
        self.assertTrue((out[mask] >= rgb[mask]).all())
        self.assertTrue((np.diff(out[mask].astype(int)) < 0).all())  # still orange
        self.assertEqual(tuple(out[7, 5]), clean_style.OUTLINE)
        self.assertEqual(outlined.sum() - mask.sum(), 2 * (20 + 10))

    def test_empty_icon_stays_empty(self):
        self.assertFalse(clean_style.clean_icon(*empty_icon())[1].any())


TABLE = "\r\n".join("\t".join(row) for row in (
    ("LevelName", "TileName", "Style", "StartSequence", "EndSequence") + ("Type", "Cel") * 4,
    ("3 Jungle", "wl", "10", "0", "7", "tree01", "5") + ("", "-1") * 3,
    ("Expansion",) + ("",) * 12,
    ("3 Spider", "wl", "0", "0", "-1", "Wall", "6") + ("", "-1") * 3,
    ("3 Spider", "fl", "0", "2", "3", "Stairs", "8") + ("", "-1") * 3,
    ("3 Spider", "fl", "1", "5", "-1", "Stairs", "8") + ("", "-1") * 3,
    ("1 Town", "wl", "0", "0", "0", "Wall", "7") + ("", "-1") * 3)) + "\r\n"


class AutomapTableTest(unittest.TestCase):
    def setUp(self):
        self.rows = automap_table.read_table(TABLE.encode("latin-1"))

    def test_binary_layout(self):
        data = automap_table.write_bin(self.rows)
        self.assertEqual(len(data), 4 + 44 * 5)
        self.assertEqual(data[:4], bytes([5, 0, 0, 0]))
        self.assertEqual(data[4:36], b"3 Jungle".ljust(16, b"\0") + b"wl".ljust(8, b"\0") + bytes([10, 0, 7, 0, 5, 0, 0, 0]))
        self.assertEqual(data[36:48], b"\xff" * 12)

    def test_floors_fill_only_free_dungeon_tiles(self):
        rows = automap_table.add_floors(self.rows, (19,), automap_table.DUNGEONS, automap_table.FLOOR_STYLES)
        floors = [row[:5] for row in rows if row[5][0] == 19]
        self.assertEqual({row[0] for row in floors}, {"3 Spider"})
        self.assertEqual([row[3:] for row in floors if row[2] == 0], [(0, 1), (4, 63)])
        self.assertEqual([row[3:] for row in floors if row[2] == 1], [(0, 4)])
        self.assertEqual([row for row in rows if row[5][0] != 19], self.rows)
        self.assertEqual(rows[-1][0], "1 Town")  # each level stays in one block


    def test_floors_can_vary_and_cover_other_levels(self):
        rows = automap_table.add_floors(self.rows, (19, 189), ("1 Town",), (0, 4))
        added = [row for row in rows if row[5][0] == 19]
        self.assertEqual([row[:5] for row in added], [("1 Town", "fl", 0, 0, 63), ("1 Town", "fl", 4, 0, 63)])
        self.assertEqual(added[0][5], (19, 189, -1, -1))


class ParchmentStyleTest(unittest.TestCase):
    def draw(self, color, step=2, **options):
        """Draws a ground tile that has one dot of the color every `step` pixels."""
        rgb, mask = empty_icon()
        y, x = np.indices(mask.shape)
        dots = clean_style.tile_diamond(32, 16) & ((x + y) % step == 0)
        rgb[dots], mask[dots] = color, True
        return parchment_style.draw_icon(5, rgb, mask, **{"is_tree": False, "is_floor": True, **options})

    def test_ground_and_water_tiles_are_solid(self):
        for color in (GRAY, TAN, (60, 60, 200)):
            np.testing.assert_array_equal(self.draw(color)[1], clean_style.tile_diamond(32, 16))

    def test_water_does_not_look_like_a_trail(self):
        water, trail = self.draw((60, 60, 200))[0], self.draw((90, 80, 60), step=4)[0]
        colors = lambda rgb: {tuple(c) for c in rgb.reshape(-1, 3).tolist()}
        self.assertIn(parchment_style.WATER[0], colors(water))
        self.assertFalse(colors(trail) & set(parchment_style.WATER[:2]))

    def test_trees_come_in_more_than_one_shape(self):
        trees = [self.draw(GRAY, is_tree=True)[1], parchment_style.tree_icon(6, 32, 16)[1]]
        self.assertFalse(np.array_equal(*trees))

    def test_see_through_drops_half_of_the_land(self):
        icon = parchment_style.land_icon(1, 32, 16)
        self.assertAlmostEqual(parchment_style.see_through(icon)[1].sum() / icon[1].sum(), 0.5, delta=0.05)

    def test_small_floor_covers_its_tile(self):
        small = parchment_style.small_icon(self.draw((60, 60, 200)), is_floor=True)
        self.assertTrue(small[1][clean_style.tile_diamond(16, 8)].all())


class MarkersTest(unittest.TestCase):
    def test_markers_fit_both_sheets(self):
        for art in build_mod.MARKERS.values():
            for cell in (build_mod.LARGE_CELL, build_mod.SMALL_CELL):
                self.assertTrue(markers.marker_icon(art, *cell)[1].any())

    def test_exit_gets_an_arrow_even_at_the_edge_of_the_icon(self):
        for x in (0, 15):
            passage = np.zeros((32, 16), bool)
            passage[20:26, x] = True
            rgb, mask = markers.exit_icon(empty_icon(), passage)
            self.assertEqual(mask.sum(), sum(code != "." for row in markers.ARROW[0] for code in row))
            self.assertIn(list(markers.COLORS["G"]), rgb.reshape(-1, 3).tolist())


class ObjectsTableTest(unittest.TestCase):
    ROWS = (("Chest3", 4, 0), ("casket", 4, 0), ("Barrel", 5, 0), ("Shrine", 2, 310), ("Hellforge", 49, 0))

    def setUp(self):
        self.text = "\r\n".join(["Name\tOperateFn\tAutoMap", *("\t".join(map(str, row)) for row in self.ROWS)]).encode()
        self.table = len(self.ROWS).to_bytes(4, "little") + b"".join(
            bytes(range(200)) + bytes(244) + row[2].to_bytes(4, "little") for row in self.ROWS)

    def test_only_useful_objects_without_an_icon_change(self):
        out = objects_table.show_objects(self.table, self.text, chest=1, loot=2, quest=3, exit_=4)
        self.assertEqual([int.from_bytes(out[448 + 448 * k:452 + 448 * k], "little") for k in range(5)], [1, 2, 0, 310, 3])
        self.assertEqual(sum(a != b for a, b in zip(out, self.table)), 3)

    def test_rejects_tables_of_different_versions(self):
        with self.assertRaises(ValueError):
            objects_table.show_objects(self.table, self.text.replace(b"310", b"311"), 1, 2, 3, 4)


class BuildModTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.source, self.output = Path(self.folder.name, "game"), Path(self.folder.name, "out")
        self.palette = make_palette()
        icons = [build_mod.to_palette(*icon, self.palette) for icon in (wall_icon(), empty_icon())]
        icons.append(icons[0][14:, :12])  # a cropped frame
        icons += [icons[0]] * (build_mod.WAYPOINT_FRAME + 2 - len(icons))
        self.sheet = Dc6([Frame(p) for p in icons])
        self.write("Data/Global/UI/Automap/MaxiMap.dc6", write_dc6(self.sheet))
        self.write("Data/Global/UI/Automap/MaxiMapS.dc6", write_dc6(Dc6([Frame(p[::2, ::2]) for p in icons])))
        self.write("Data/Global/Excel/AutoMap.txt", TABLE.encode("latin-1"))
        self.write("Data/Global/Palette/ACT1/Pal.dat", self.palette[:, ::-1].tobytes())

    def write(self, relative, data):
        path = self.source / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def built_sheet(self, **options):
        mod = build_mod.build(self.source, self.output, "CleanMap", **{"style": "clean", **options})
        return read_dc6((mod / "data/global/ui/automap/MaxiMap.dc6").read_bytes())

    def test_builds_a_mod_folder(self):
        sheet = self.built_sheet()
        self.assertEqual([f.pixels.shape for f in sheet.frames], [f.pixels.shape for f in self.sheet.frames])
        self.assertFalse(np.array_equal(sheet.frames[0].pixels, self.sheet.frames[0].pixels))
        np.testing.assert_array_equal(sheet.frames[2].pixels, sheet.frames[0].pixels[14:, :12])

    def test_forest_and_dungeon_icons(self):
        frames = self.built_sheet().frames
        forest, dungeon, town = (frames[n].pixels != 0 for n in (5, 6, 7))
        np.testing.assert_array_equal(forest, clean_style.forest_icon(32, 16)[1])
        self.assertLess(dungeon.sum(), town.sum())
        np.testing.assert_array_equal(frames[build_mod.FLOOR_FRAME].pixels != 0, clean_style.floor_icon(32, 16)[1])

    def test_parchment_fills_the_land(self):
        mod = build_mod.build(self.source, self.output, "ParchmentMap")
        table = (mod / "data/global/excel/automap.bin").read_bytes()
        self.assertGreater(int.from_bytes(table[:4], "little"), 100)
        for name, cell in (("MaxiMap", (32, 16)), ("MaxiMapS", (16, 8))):
            sheet = read_dc6((mod / f"data/global/ui/automap/{name}.dc6").read_bytes())
            for number in build_mod.LAND_FRAMES:
                np.testing.assert_array_equal(sheet.frames[number].pixels != 0, clean_style.tile_diamond(*cell))

    def test_small_sheet_follows_the_large_one(self):
        mod = build_mod.build(self.source, self.output, "CleanMap", style="clean")
        small = read_dc6((mod / "data/global/ui/automap/MaxiMapS.dc6").read_bytes())
        shown = small.frames[5].pixels != 0
        self.assertTrue(shown.any())
        self.assertFalse(shown[:12].any())

    def test_waypoint_only_changes_nothing_else(self):
        changed = [not np.array_equal(a.pixels, b.pixels) for a, b in zip(self.built_sheet(waypoint_only=True).frames, self.sheet.frames)]
        self.assertEqual(np.flatnonzero(changed).tolist(), [build_mod.WAYPOINT_FRAME])

    def test_uses_only_colors_shared_by_every_act(self):
        colors = self.palette[None, 1:].copy()
        used = build_mod.to_palette(colors, np.ones(colors.shape[:2], bool), self.palette)
        self.assertFalse(np.isin(used, np.arange(225, 255)).any())

    def test_reports_missing_files(self):
        with self.assertRaisesRegex(FileNotFoundError, "palette"):
            build_mod.build(self.output, self.output, "CleanMap")


if __name__ == "__main__":
    unittest.main()
