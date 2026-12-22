"""Renders the scenes recorded by the simulator. The scenery is made up.

Usage: python3 tests/render_scenes.py OUTPUT.png
"""
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

WIDTH, HEIGHT, SCREEN_SCALE, MAP_SCALE = 1920, 1080, 28.8, 2.9
BUILD = Path(__file__).resolve().parent.parent / "build"
ROOMS = [(4870, 5050, 60, 60), (4930, 5060, 50, 20), (4970, 4960, 70, 120), (5040, 4950, 45, 45), (5040, 5000, 30, 14), (5070, 4995, 60, 60)]
MAP_ICONS = [(5060, 4970, (56, 150, 255)), (4900, 5080, (74, 222, 128))]
SCENES = [
    ("scene_waypoint.txt", "1. Automap open: waypoint locked", "The ring marks the target on the map and the arrow points to it"),
    ("scene_visible.txt", "2. Automap closed: target in view", "A marker appears over the place"),
]


def font(size, bold=True):
    name = "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"
    return ImageFont.truetype(f"/usr/share/fonts/truetype/dejavu/{name}", max(8, int(size)))


def isometric(dx, dy, scale):
    return (dx - dy) * scale, (dx + dy) * scale / 2


def color(values):
    return tuple(int(float(v) * 255) for v in values)


def draw_scenery(player_x, player_y):
    rng = random.Random(5)
    image = Image.new("RGB", (WIDTH, HEIGHT), (13, 12, 14))
    draw = ImageDraw.Draw(image)

    def project(x, y):
        px, py = isometric(x - player_x, y - player_y, SCREEN_SCALE)
        return WIDTH / 2 + px, HEIGHT * 0.46 + py

    for room_x, room_y, w, h in ROOMS:
        for x in range(room_x, room_x + w, 5):
            for y in range(room_y, room_y + h, 5):
                tile = [project(x, y), project(x + 5, y), project(x + 5, y + 5), project(x, y + 5)]
                xs, ys = zip(*tile)
                if max(xs) < 0 or min(xs) > WIDTH or max(ys) < 0 or min(ys) > HEIGHT:
                    continue
                v = rng.randint(-5, 5)
                draw.polygon(tile, fill=(52 + v, 45 + v, 38 + v), outline=(38, 33, 28))
    cx, cy = WIDTH / 2, HEIGHT * 0.46
    light = Image.new("L", (WIDTH, HEIGHT), 70)
    ImageDraw.Draw(light).ellipse((cx - 620, cy - 400, cx + 620, cy + 400), fill=255)
    image = Image.composite(image, Image.new("RGB", (WIDTH, HEIGHT), (6, 6, 8)), light.filter(ImageFilter.GaussianBlur(150)))
    draw = ImageDraw.Draw(image, "RGBA")
    draw.ellipse((cx - 30, cy - 13, cx + 30, cy + 13), fill=(0, 0, 0, 130))
    draw.rounded_rectangle((cx - 15, cy - 78, cx + 15, cy), 10, fill=(122, 98, 70))
    draw.ellipse((cx - 13, cy - 104, cx + 13, cy - 78), fill=(196, 160, 126))
    return image, draw


def draw_automap(draw, player_x, player_y):
    def project(x, y):
        px, py = isometric(x - player_x, y - player_y, MAP_SCALE)
        return WIDTH / 2 + px, HEIGHT / 2 + py

    for x, y, w, h in ROOMS:
        draw.polygon([project(x, y), project(x + w, y), project(x + w, y + h), project(x, y + h)], fill=(44, 58, 78, 190))
    for x, y, w, h in ROOMS:
        draw.line([project(x, y + h), project(x, y), project(x + w, y)], fill=(200, 214, 232, 220), width=4)
    x, y = project(player_x, player_y)
    for width, fill in ((7, (0, 0, 0)), (3, (255, 255, 255))):
        draw.line((x - 11, y - 6, x + 11, y + 6), fill=fill, width=width)
        draw.line((x - 11, y + 6, x + 11, y - 6), fill=fill, width=width)
    for icon_x, icon_y, fill in MAP_ICONS:
        x, y = project(icon_x, icon_y)
        draw.polygon([(x - 13, y), (x, y - 7), (x + 13, y), (x, y + 7)], fill=fill, outline=(10, 14, 22))


def draw_hud(draw):
    draw.rectangle((WIDTH * 0.2, HEIGHT * 0.87, WIDTH * 0.8, HEIGHT), fill=(24, 21, 19))
    for left, fill in ((0.17, (120, 16, 16)), (0.73, (20, 40, 130))):
        draw.ellipse((WIDTH * left, HEIGHT * 0.8, WIDTH * (left + 0.1), HEIGHT), fill=fill, outline=(70, 60, 48), width=6)


def draw_plugin_output(draw, lines):
    for line in lines:
        kind, *values = line.split()
        if kind == "T":
            points = list(map(float, values[:6]))
            draw.polygon(list(zip(points[::2], points[1::2])), fill=color(values[6:10]))
        elif kind == "C":
            x, y, radius, thickness = map(float, values[:4])
            r = radius + thickness / 2
            draw.ellipse((x - r, y - r, x + r, y + r), outline=color(values[4:8]), width=max(1, round(thickness)))
        elif kind == "X":
            x, y, size = map(float, values[:3])
            draw.text((x, y), " ".join(values[7:]), font=font(size * 0.82), fill=color(values[3:7]))


def render_scene(name):
    lines = (BUILD / name).read_text().splitlines()
    _, x, y, map_shown = lines[0].split()
    image, draw = draw_scenery(float(x), float(y))
    if map_shown == "1":
        draw_automap(draw, float(x), float(y))
    draw_hud(draw)
    draw_plugin_output(draw, lines[1:])
    return image


def main(output):
    sheet = Image.new("RGB", (len(SCENES) * 1310 + 30, 850), (12, 12, 16))
    draw = ImageDraw.Draw(sheet)
    for k, (name, title, subtitle) in enumerate(SCENES):
        x = 30 + k * 1310
        draw.text((x, 20), title, font=font(32), fill=(245, 245, 245))
        draw.text((x, 64), subtitle, font=font(23, False), fill=(180, 184, 196))
        sheet.paste(render_scene(name).resize((1280, 720), Image.LANCZOS), (x, 108))
    sheet.save(output)


if __name__ == "__main__":
    main(sys.argv[1])
