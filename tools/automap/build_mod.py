"""Builds an automap mod for the original Diablo II: Lord of Destruction from your own extracted game files.

  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR                 # clean style
  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --waypoint-only # quick in-game check

EXTRACTED_DIR must contain data/global/ui/automap/*.dc6 and data/global/palette/act1/pal.dat.
Copy the resulting data folder into a copy of the game folder and start Game.exe with -direct.
"""
import argparse
import sys
from pathlib import Path

import numpy as np

import clean_style
from dc6 import Dc6, read_dc6, read_palette, write_dc6

ICON_SHEETS = ("maximap.dc6", "maximaps.dc6")
AUTOMAP_DIR = "data/global/ui/automap"
PALETTE_PATH = "data/global/palette/act1/pal.dat"
# Frame numbers come from the AutoMap column of objects.txt.
WAYPOINT_FRAME = 307
TREE_OF_INIFUSS_FRAME = 313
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


def restyle(sheet: Dc6, palette: np.ndarray, waypoint_only: bool = False) -> int:
    """Restyles the frames in place and returns how many changed."""
    cell_h = max(f.pixels.shape[0] for f in sheet.frames)
    cell_w = max(f.pixels.shape[1] for f in sheet.frames)
    changed = 0
    for number, frame in enumerate(sheet.frames):
        height, width = frame.pixels.shape
        cell = np.zeros((cell_h, cell_w), np.uint8)  # smaller frames sit at the bottom left of the cell
        cell[cell_h - height:, :width] = frame.pixels
        rgb, opaque = palette[cell], cell != 0
        if number == WAYPOINT_FRAME:
            icon = clean_style.waypoint_icon(cell_h, cell_w)
        elif waypoint_only:
            continue
        elif number == TREE_OF_INIFUSS_FRAME:
            icon = clean_style.brighten(rgb, opaque)
        elif cell_w < 16:  # the small sheet has too few pixels for the patterns
            icon = clean_style.brighten(rgb, opaque, outline=False)
        else:
            icon = clean_style.clean_icon(rgb, opaque)
        result = to_palette(*icon, palette)[cell_h - height:, :width]
        changed += not np.array_equal(result, frame.pixels)
        frame.pixels = result
    return changed


def build(source: Path, output: Path, name: str, waypoint_only: bool = False) -> Path:
    palette_file, automap_dir = find_file(source, PALETTE_PATH), find_file(source, AUTOMAP_DIR)
    if palette_file is None:
        raise FileNotFoundError(f"missing {PALETTE_PATH} in {source}")
    sheets = [p for p in automap_dir.iterdir() if p.name.lower() in ICON_SHEETS] if automap_dir else []
    if not sheets:
        raise FileNotFoundError(f"missing {AUTOMAP_DIR}/MaxiMap.dc6 in {source}")
    palette = read_palette(palette_file.read_bytes())
    target = output / name / AUTOMAP_DIR
    target.mkdir(parents=True, exist_ok=True)
    for path in sorted(sheets):
        sheet = read_dc6(path.read_bytes())
        changed = restyle(sheet, palette, waypoint_only)
        (target / path.name).write_bytes(write_dc6(sheet))
        print(f"{path.name}: {changed} of {len(sheet.frames)} icons changed")
    return output / name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--name", default="clean-map", help="output folder name (default: clean-map)")
    parser.add_argument("--waypoint-only", action="store_true", help="change only the waypoint icon, to check that the game uses these files")
    args = parser.parse_args()
    try:
        print(f"Created {build(args.source, args.output, args.name, args.waypoint_only)}")
    except (FileNotFoundError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
