#!/usr/bin/env python3
"""Turns the SVG icons of this folder into ../src/icon_data.h. Needs: pip install pillow resvg-py"""
import io
from pathlib import Path

import resvg_py
from PIL import Image

FOLDER = Path(__file__).parent
# The name in the plugin, the file, and the size in pixels.
ICONS = [
    ("ICON_QUEST", "scroll-unfurled", 13), ("ICON_EXIT", "exit-door", 13), ("ICON_WAYPOINT", "portal", 13),
    ("ICON_BOSS", "daemon-skull", 13), ("ICON_CHEST", "chest", 13), ("ICON_MARK", "position-marker", 13),
    ("ICON_UNIQUE", "crown", 13), ("ICON_SET", "breastplate", 13), ("ICON_RUNE", "rune-stone", 13),
    ("ICON_TAB_MAP", "treasure-map", 18), ("ICON_TAB_POTIONS", "round-potion", 18), ("ICON_TAB_ITEMS", "knapsack", 18),
    ("ICON_TAB_LOOT", "swap-bag", 18), ("ICON_TAB_INTERFACE", "eyeball", 18), ("ICON_TAB_CHRISTMAS", "pine-tree", 18),
    ("ICON_TAB_KEYS", "keyboard", 18),
]
FULL, HALF = 150, 70  # how much of a pixel the shape covers, of 255


def draw(name: str, size: int) -> list[str]:
    svg = (FOLDER / f"{name}.svg").read_text()
    shape = Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg, width=512, height=512)))).getchannel("A")
    shape = shape.crop(shape.getbbox())
    scale = size / max(shape.size)
    width, height = (max(1, round(side * scale)) for side in shape.size)
    small = shape.resize((width, height), Image.Resampling.BOX)
    icon = Image.new("L", (size, size))
    icon.paste(small, ((size - width) // 2, (size - height) // 2))
    return ["".join("#" if icon.getpixel((x, y)) >= FULL else "+" if icon.getpixel((x, y)) >= HALF else "." for x in range(size)) for y in range(size)]


def main() -> None:
    lines = ["#pragma once", "// Made by icons/make_icons.py from the icons of https://game-icons.net (CC BY 3.0, see icons/README.md).",
             "// # has the color of the icon, + a darker one, and . nothing.", "", "namespace target_finder {", ""]
    for name, file, size in ICONS:
        lines.append(f"constexpr const char* {name}[] = {{  // {file}")
        lines += [f'\t"{row}",' for row in draw(file, size)]
        lines += ["};", ""]
    (FOLDER / "../src/icon_data.h").write_text("\n".join(lines + ["}", ""]))


if __name__ == "__main__":
    main()
