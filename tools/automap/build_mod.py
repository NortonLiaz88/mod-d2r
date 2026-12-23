"""Builds an automap mod for the original Diablo II: Lord of Destruction from your own extracted game files.

  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR                 # parchment style
  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --see-through   # the game shows through the full-screen map
  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --style clean   # thin colored lines
  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --waypoint-only # quick in-game check

EXTRACTED_DIR must contain data/global/ui/automap/*.dc6, data/global/excel/automap.txt and
data/global/palette/act1/pal.dat.
Copy the resulting data folder into a copy of the game folder and start Game.exe with -direct.
"""
import argparse
import sys
from pathlib import Path

import numpy as np

import automap_table
import clean_style
import parchment_style
from dc6 import Dc6, read_dc6, read_palette, write_dc6

LARGE_CELL, SMALL_CELL = (32, 16), (16, 8)  # height and width of the icons
AUTOMAP_DIR = "data/global/ui/automap"
TABLE_DIR = "data/global/excel"
PALETTE_PATH = "data/global/palette/act1/pal.dat"
# Frame numbers come from the AutoMap column of objects.txt.
WAYPOINT_FRAME = 307
TREE_OF_INIFUSS_FRAME = 313
LAND_FRAMES = (19, 189, 222, 260)  # guide tiles that the game never shows
FLOOR_FRAME = LAND_FRAMES[0]
STYLES = ("parchment", "clean")
ACT_SPECIFIC_COLORS = slice(225, 255)  # these palette entries change from act to act


def find_file(root: Path, relative: str):
    """Finds a file without regard to case, because extractors differ in how they name folders."""
    current = root
    for part in relative.split("/"):
        if not current.is_dir():
            return None
        current = next((p for p in current.iterdir() if p.name.lower() == part.lower()), None)
        if current is None:
            return None
    return current


def to_palette(rgb: np.ndarray, opaque: np.ndarray, palette: np.ndarray) -> np.ndarray:
    """Maps each color to the nearest palette entry that is the same in every act. Index 0 stays transparent."""
    out = np.zeros(opaque.shape, np.uint8)
    if opaque.any():
        colors, inverse = np.unique(rgb[opaque], axis=0, return_inverse=True)
        difference = (colors[:, None].astype(int) - palette[None, 1:].astype(int)) ** 2
        distance = (difference * (3, 6, 1)).sum(-1)
        distance[:, ACT_SPECIFIC_COLORS.start - 1:ACT_SPECIFIC_COLORS.stop - 1] = np.iinfo(distance.dtype).max
        out[opaque] = (1 + distance.argmin(1))[inverse.reshape(-1)]
    return out


def frame_cell(frame, height: int, width: int) -> np.ndarray:
    """Smaller frames sit at the bottom left of the cell."""
    cell = np.zeros((height, width), np.uint8)
    cell[height - frame.pixels.shape[0]:, :frame.pixels.shape[1]] = frame.pixels
    return cell


def design_icon(number: int, rgb: np.ndarray, opaque: np.ndarray, uses: set):
    """Draws the clean version of one large icon. `uses` holds the (level, label) pairs from automap.txt."""
    if number == WAYPOINT_FRAME:
        return clean_style.waypoint_icon(*opaque.shape)
    if number == FLOOR_FRAME:
        return clean_style.floor_icon(*opaque.shape)
    if number == TREE_OF_INIFUSS_FRAME:
        return clean_style.brighten(rgb, opaque)
    if any(label.lower().startswith("tree") for _, label in uses):
        return clean_style.forest_icon(*opaque.shape)
    if uses and all(level in automap_table.DUNGEONS for level, _ in uses):
        return clean_style.dungeon_icon(rgb, opaque)
    return clean_style.clean_icon(rgb, opaque)


def draw_parchment(large: Dc6, small: Dc6, palette: np.ndarray, table: list, see_through: bool = False) -> None:
    """Draws both sheets in place in the parchment style. The mini map is always solid, because it hides little."""
    uses, floors = automap_table.icon_uses(table), automap_table.floor_icons(table)
    for number, frame in enumerate(large.frames):
        cell = frame_cell(frame, *LARGE_CELL)
        is_tree = number != TREE_OF_INIFUSS_FRAME and any(
            label.lower().startswith("tree") for _, label in uses.get(number, ()))
        is_floor = number in floors
        if number in LAND_FRAMES:
            icon = parchment_style.land_icon(number, *LARGE_CELL)
        elif number == WAYPOINT_FRAME:
            icon = parchment_style.over(parchment_style.land_icon(number, *LARGE_CELL), clean_style.waypoint_icon(*LARGE_CELL))
        else:
            icon = parchment_style.draw_icon(number, palette[cell], cell != 0, is_tree, is_floor)
        set_pixels(frame, parchment_style.see_through(icon) if see_through else icon, LARGE_CELL[0], palette)
        if number >= len(small.frames):
            continue
        if number == WAYPOINT_FRAME:
            icon = parchment_style.over(parchment_style.land_icon(number, *SMALL_CELL), clean_style.waypoint_icon(*SMALL_CELL))
        elif number in LAND_FRAMES:
            icon = parchment_style.land_icon(number, *SMALL_CELL)
        else:
            icon = parchment_style.small_icon(icon, is_floor)
        set_pixels(small.frames[number], icon, SMALL_CELL[0], palette)


def set_pixels(frame, icon, cell_height: int, palette: np.ndarray) -> None:
    height, width = frame.pixels.shape
    frame.pixels = to_palette(*icon, palette)[cell_height - height:, :width]


def restyle(large: Dc6, small: Dc6 | None, palette: np.ndarray, uses: dict, waypoint_only: bool = False) -> None:
    """Draws both sheets in place in the clean style. The small icons follow the design of the large ones."""
    for number, frame in enumerate(large.frames):
        if waypoint_only and number != WAYPOINT_FRAME:
            continue
        cell = frame_cell(frame, *LARGE_CELL)
        rgb, opaque = palette[cell], cell != 0
        icon = design_icon(number, rgb, opaque, uses.get(number, set()))
        set_pixels(frame, icon, LARGE_CELL[0], palette)
        if small is None or number >= len(small.frames):
            continue
        frame = small.frames[number]
        cell = frame_cell(frame, *SMALL_CELL)
        if number == WAYPOINT_FRAME:
            icon = clean_style.waypoint_icon(*SMALL_CELL)
        elif number == TREE_OF_INIFUSS_FRAME or (number != FLOOR_FRAME and clean_style.is_drawing(rgb, opaque)):
            icon = clean_style.brighten(palette[cell], cell != 0, outline=False)
        else:
            icon = clean_style.half_size(*icon)
        set_pixels(frame, icon, SMALL_CELL[0], palette)


def build(source: Path, output: Path, name: str, style: str = "parchment", see_through: bool = False,
          waypoint_only: bool = False) -> Path:
    paths = {key: find_file(source, path) for key, path in (
        ("large", f"{AUTOMAP_DIR}/MaxiMap.dc6"), ("small", f"{AUTOMAP_DIR}/MaxiMapS.dc6"),
        ("table", f"{TABLE_DIR}/automap.txt"), ("palette", PALETTE_PATH))}
    missing = [key for key, path in paths.items() if path is None]
    if missing:
        raise FileNotFoundError(f"missing in {source}: {', '.join(missing)} (see the README for the list of files)")
    palette = read_palette(paths["palette"].read_bytes())
    table = automap_table.read_table(paths["table"].read_bytes())
    large, small = read_dc6(paths["large"].read_bytes()), read_dc6(paths["small"].read_bytes())
    if waypoint_only or style == "clean":
        restyle(large, small, palette, automap_table.icon_uses(table), waypoint_only)
        table = automap_table.add_floors(table, (FLOOR_FRAME,), automap_table.DUNGEONS, automap_table.FLOOR_STYLES)
    else:
        draw_parchment(large, small, palette, table, see_through)
        levels = {row[0] for row in table}.difference(automap_table.WITHOUT_GROUND)
        table = automap_table.add_floors(table, LAND_FRAMES, levels, automap_table.ALL_STYLES)

    files = {f"{AUTOMAP_DIR}/MaxiMap.dc6": write_dc6(large), f"{AUTOMAP_DIR}/MaxiMapS.dc6": write_dc6(small)}
    if not waypoint_only:
        files[f"{TABLE_DIR}/automap.bin"] = automap_table.write_bin(table)
    for relative, data in files.items():
        target = output / name / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    return output / name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--name", help="output folder name (default: the style and -map)")
    parser.add_argument("--style", choices=STYLES, default=STYLES[0])
    parser.add_argument("--see-through", action="store_true", help="parchment only: let the game show through the full-screen map")
    parser.add_argument("--waypoint-only", action="store_true", help="change only the waypoint icon, to check that the game uses these files")
    args = parser.parse_args()
    try:
        print(f"Created {build(args.source, args.output, args.name or f'{args.style}-map', args.style, args.see_through, args.waypoint_only)}")
    except (FileNotFoundError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
