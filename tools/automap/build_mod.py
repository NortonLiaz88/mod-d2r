"""Builds an automap mod for Diablo II: Resurrected from your own extracted game files.

  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR                 # clean style
  python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --waypoint-only # quick in-game check

EXTRACTED_DIR must contain data/global/ui/automap/*.dc6 and data/global/palette/act1/pal.dat.
Copy the resulting folder to <D2R>/mods/ and start the game with -mod <name>.
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np

import clean_style
from dc6 import Dc6, read_dc6, read_palette, write_dc6

ICON_SHEETS = ("maximap.dc6", "maximaps.dc6")
AUTOMAP_DIR = "data/global/ui/automap"
PALETTE_PATH = "data/global/palette/act1/pal.dat"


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
    """Maps each color to the nearest palette entry. Index 0 stays reserved for transparency."""
    out = np.zeros(opaque.shape, np.uint8)
    if opaque.any():
        colors, inverse = np.unique(rgb[opaque], axis=0, return_inverse=True)
        difference = (colors[:, None].astype(int) - palette[None, 1:].astype(int)) ** 2
        out[opaque] = (1 + (difference * (3, 6, 1)).sum(-1).argmin(1))[inverse.reshape(-1)]
    return out


def restyle(sheet: Dc6, palette: np.ndarray, waypoint_only: bool = False) -> int:
    """Restyles the frames in place and returns how many changed."""
    cell_h = max(f.pixels.shape[0] for f in sheet.frames)
    cell_w = max(f.pixels.shape[1] for f in sheet.frames)
    changed = 0
    for frame in sheet.frames:
        height, width = frame.pixels.shape
        cell = np.zeros((cell_h, cell_w), np.uint8)  # smaller frames sit at the bottom left of the cell
        cell[cell_h - height:, :width] = frame.pixels
        rgb, opaque = palette[cell], cell != 0
        if waypoint_only and not clean_style.is_waypoint(rgb, opaque):
            continue
        result = to_palette(*clean_style.clean_icon(rgb, opaque), palette)[cell_h - height:, :width]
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
    root = output / name / f"{name}.mpq"
    target = root / AUTOMAP_DIR
    target.mkdir(parents=True, exist_ok=True)
    for path in sorted(sheets):
        sheet = read_dc6(path.read_bytes())
        changed = restyle(sheet, palette, waypoint_only)
        (target / path.name).write_bytes(write_dc6(sheet))
        print(f"{path.name}: {changed} of {len(sheet.frames)} icons changed")
    (root / "modinfo.json").write_text(json.dumps({"name": name, "savepath": f"{name}/"}, indent=2) + "\n")
    version_file = find_file(source, "data/global/dataversionbuild.txt")
    if version_file:  # without this file the game warns that the mod is out of date
        (root / "data/global" / version_file.name).write_bytes(version_file.read_bytes())
    return output / name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--name", default="CleanMap", help="mod folder name (default: CleanMap)")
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
