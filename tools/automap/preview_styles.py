"""Draws a sample dungeon in each automap style, within the limits of the game's icons:
one icon of up to 16x32 px per tile, with no partial transparency.

Usage: python3 preview_styles.py OUTPUT.png
"""
import random
import sys

from PIL import Image, ImageDraw, ImageFont

TILE_W, TILE_H, SCALE, GRID = 16, 32, 3, 27
MAP_W, MAP_H = GRID * 16 + 24, GRID * 8 + 44
ROOMS = [(1, 9, 7, 7), (11, 1, 7, 6), (11, 10, 6, 6), (20, 8, 6, 8), (10, 19, 8, 6), (1, 20, 5, 5), (21, 20, 5, 5)]
CORRIDORS = [(8, 12, 3, 2), (13, 7, 2, 3), (17, 12, 3, 2), (13, 16, 2, 3), (6, 22, 4, 2), (18, 22, 3, 2), (22, 16, 2, 4)]
FLOOR = {(x + i, y + j) for x, y, w, h in ROOMS + CORRIDORS for i in range(w) for j in range(h)}
ITEMS = [("waypoint", 4, 12), ("exit", 14, 2), ("chest", 24, 9), ("shrine", 14, 13), ("boss", 14, 22), ("chest", 2, 22), ("exit", 23, 23)]
PLAYER = (6, 14)

ICONS = {
    "exit": ["........GGG", "........GGg", ".....GGGGGg", ".....GGgGGg", "..GGGGGgGGg", "..GGgGGgGGg", "GGGGgGGgGGg", "GGgGgGGgGGg"],
    "waypoint": ["......B......", "....BBBBB....", "..BBB.L.BBB..", "BBB..LLL..BBB", "..BBB.L.BBB..", "....BBBBB....", "......B......"],
    "boss": ["..WWWWW..", ".WWWWWWW.", "WWWWWWWWW", "WRRWWWRRW", "WRRWWWRRW", "WWWWKWWWW", ".WWWWWWW.", "..WKWKW..", "..WKWKW.."],
    "chest": [".YYYYYYYYY.", "YOOOOOOOOOY", "YOOOOOOOOOY", "YYYYYKYYYYY", "YOOOYKYOOOY", "YOOOOOOOOOY", "YYYYYYYYYYY"],
    "shrine": ["...C...", "..CCC..", ".CCWCC.", ".CWWWC.", "..CWC..", "...S...", "..SSS..", ".SSSSS."],
}
CHRISTMAS_ICONS = {
    "exit": [".....Y.....", "....YYY....", ".....G.....", "....GGG....", "...GGRGG...", "....GGG....", "..GGGGGGG..", ".GGYGGGRGG.",
             "...GGGGG...", ".GGGRGGGGG.", "GGYGGGGYGGG", "....OOO....", "....OOO...."],
    "waypoint": [".....L.....", ".L...L...L.", "..L.LLL.L..", "...L.L.L...", ".L..LLL..L.", "LLLLLBLLLLL", ".L..LLL..L.", "...L.L.L...",
                 "..L.LLL.L..", ".L...L...L.", ".....L....."],
    "boss": [".....RRR.", "...RRRRRW", "..RRRRRRW", ".RRRRRRR.", "WWWWWWWWW", "WWWWWWWWW", "WKKWWWKKW", "WKKWWWKKW", "WWWWKWWWW", ".WWWWWWW.", "..WKWKW.."],
    "chest": ["..YY.YY..", "...YYY...", "RRRRYRRRR", "RRRRYRRRR", "YYYYYYYYY", "RRRRYRRRR", "RRRRYRRRR", "RRRRYRRRR"],
    "shrine": ["...Y...", "..YYY..", "..YOY..", "...K...", "..WWW..", "..WRW..", "..RWW..", "..WWR..", ".GGGGG."],
}
COLORS = {"G": (74, 222, 128), "g": (22, 130, 70), "B": (56, 150, 255), "L": (170, 225, 255), "W": (244, 240, 230), "R": (226, 48, 48),
          "K": (24, 20, 24), "Y": (255, 214, 84), "O": (166, 98, 34), "C": (200, 130, 255), "S": (150, 150, 165)}
CANDY_RED, CANDY_WHITE = (214, 40, 48), (250, 246, 246)

STYLES = {
    "clean": dict(title="Clean", subtitle="Filled ground, crisp walls and strong icon colors", floor=[(44, 58, 78)] * 3 + [(48, 63, 84)],
                  top=(214, 226, 240), side=(112, 134, 164), front=(150, 172, 200), icons=ICONS, outline=(10, 14, 22), player=(255, 255, 255), colors={}),
    "parchment": dict(title="Parchment", subtitle="An old map drawn in ink", floor=[(203, 176, 128), (199, 171, 122), (207, 181, 134)],
                      top=(74, 44, 22), side=(128, 88, 50), front=(74, 44, 22), icons=ICONS, outline=(52, 30, 16), player=(20, 60, 200),
                      colors={"G": (60, 150, 74), "g": (26, 84, 42), "B": (28, 84, 168), "L": (120, 180, 236), "R": (190, 30, 24),
                              "Y": (240, 190, 60), "C": (140, 62, 176), "S": (110, 92, 76)}),
    "christmas": dict(title="Christmas", subtitle="Snow, candy cane walls, presents and pine trees", floor=[(196, 216, 234), (204, 222, 239), (189, 210, 230)],
                      top=(255, 255, 255), side=None, front=(120, 160, 196), icons=CHRISTMAS_ICONS, outline=(20, 34, 58), player=(20, 60, 200),
                      colors={"G": (34, 148, 72), "L": (30, 120, 220), "B": (255, 255, 255)}),
}


def draw_tile(style, floor, north_west, north_east, seed):
    """One 16x32 icon that holds both the ground and the walls behind it."""
    icon = Image.new("RGBA", (TILE_W, TILE_H))
    px = icon.load()
    if floor:
        color = random.Random(seed).choice(style["floor"])
        for k in range(8):
            half = 2 * (k + 1) if k < 4 else 2 * (7 - k)
            for x in range(8 - half, 8 + half):
                px[x, 24 + k] = color + (255,)
    for x in range(16):
        left = x < 8
        if not (north_west if left else north_east):
            continue
        base = 27 - x // 2 if left else 24 + (x - 8) // 2
        if not floor:  # the near side of a room is only an edge
            px[x, base] = px[x, base - 1] = style["front"] + (255,)
            continue
        for level in range(6):
            candy = CANDY_RED if ((x % 8 + level) // 2) % 2 else CANDY_WHITE
            px[x, base - level] = (style["top"] if level >= 4 else style["side"] or candy) + (255,)
    return icon


def draw_icon(style, name):
    rows = style["icons"][name]
    icon = Image.new("RGBA", (len(rows[0]) + 2, len(rows) + 2))
    px, colors = icon.load(), {**COLORS, **style["colors"]}
    cells = [(x + 1, y + 1, code) for y, row in enumerate(rows) for x, code in enumerate(row) if code != "."]
    for x, y, _ in cells:
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            px[x + dx, y + dy] = style["outline"] + (255,)
    for x, y, code in cells:
        px[x, y] = colors[code] + (255,)
    assert icon.width <= TILE_W and icon.height <= TILE_H, name
    return icon


def tile_position(i, j):
    return (i - j) * 8 + MAP_W // 2 - 8, (i + j) * 4 + 2


def draw_map(style):
    rng = random.Random(3)
    image = Image.new("RGBA", (MAP_W, MAP_H))
    image.putdata([(20 + v, 17 + v, 14 + v, 255) for v in (rng.randint(0, 8) for _ in range(MAP_W * MAP_H))])
    for total in range(-2, 2 * GRID + 2):
        for i in range(-1, GRID + 1):
            j = total - i
            if not -1 <= j <= GRID:
                continue
            floor = (i, j) in FLOOR
            north_west, north_east = floor != ((i - 1, j) in FLOOR), floor != ((i, j - 1) in FLOOR)
            position = tile_position(i, j)
            if (floor or north_west or north_east) and min(position) >= 0:
                image.alpha_composite(draw_tile(style, floor, north_west, north_east, i * 97 + j), position)
    for name, i, j in ITEMS:
        icon, (x, y) = draw_icon(style, name), tile_position(i, j)
        image.alpha_composite(icon, (x + 8 - icon.width // 2, y + 31 - icon.height))
    draw, (x, y) = ImageDraw.Draw(image), tile_position(*PLAYER)
    x, y = x + 8, y + 28
    for width, color in ((3, (10, 10, 10)), (1, style["player"])):
        draw.line((x - 5, y - 3, x + 5, y + 3), fill=color, width=width)
        draw.line((x - 5, y + 3, x + 5, y - 3), fill=color, width=width)
    return image.convert("RGB").resize((MAP_W * SCALE, MAP_H * SCALE), Image.NEAREST)


def font(size, bold=False):
    return ImageFont.truetype(f"/usr/share/fonts/truetype/dejavu/DejaVuSans{'-Bold' if bold else ''}.ttf", size)


def main(output):
    width, height, header, legend, gap = MAP_W * SCALE, MAP_H * SCALE, 92, 74, 28
    sheet = Image.new("RGB", (len(STYLES) * (width + gap) + gap, height + header + legend + 2 * gap), (12, 12, 16))
    draw = ImageDraw.Draw(sheet)
    for k, style in enumerate(STYLES.values()):
        x, y = gap + k * (width + gap), gap
        draw.text((x, y), style["title"], font=font(38, True), fill=(245, 245, 245))
        draw.text((x, y + 50), style["subtitle"], font=font(25), fill=(180, 184, 196))
        sheet.paste(draw_map(style), (x, y + header))
        for name in ICONS:
            icon = draw_icon(style, name)
            icon = icon.resize((icon.width * 3, icon.height * 3), Image.NEAREST)
            sheet.paste(icon, (x, y + header + height + 40 - icon.height // 2), icon)
            x += icon.width + 12
            draw.text((x, y + header + height + 26), name.capitalize(), font=font(25), fill=(214, 216, 224))
            x += int(draw.textlength(name.capitalize(), font=font(25))) + 34
    sheet.save(output)


if __name__ == "__main__":
    main(sys.argv[1])
