"""The "clean" automap style: turns an original icon into a readable one.

Each kind of tile gets its own look, so that they can be told apart at a glance:
- ground and roads are faint dots, and bridges and paved floors are a dense pattern;
- water is a blue pattern that lets the game show through;
- walls and fences are light tan with a bright top edge, and thin in dungeons;
- forests are a green band on the ground, instead of tall trees that hide the game;
- tents, chests, shrines and other drawings keep their colors, but brighter;
- purple passages become green.

The original icons draw walls and ground as a checkerboard, and objects as solid drawings.
"""
import numpy as np

# Each ramp holds the shadow, the base and the highlight.
RAMPS = {
    "neutral": ((116, 100, 60), (148, 128, 100), (252, 228, 164)),
    "orange": ((150, 92, 20), (240, 170, 40), (255, 222, 120)),
    "red": ((112, 34, 34), (178, 58, 52), (238, 122, 104)),
    "blue": ((30, 62, 120), (52, 108, 190), (120, 178, 240)),
    "green": ((26, 92, 56), (52, 160, 92), (130, 226, 160)),
    "purple": ((20, 120, 66), (52, 200, 112), (150, 245, 184)),  # passages, drawn green
}
DOTS = (152, 112, 88)
PAVED = (176, 136, 72)
WATER = (56, 92, 160)
FLOOR = (96, 76, 60)
FOREST = ((36, 92, 36), (72, 160, 52))
OUTLINE = (12, 12, 14)
WAYPOINT_COLORS = {"K": OUTLINE, "B": (40, 140, 255), "W": (235, 250, 255)}
WAYPOINT_ART = (
    ".......KK.......",
    ".....KKBBKK.....",
    "...KKBBBBBBKK...",
    ".KKBBBBWWBBBBKK.",
    "KBBBBWWWWWWBBBBK",
    ".KKBBBBWWBBBBKK.",
    "...KKBBBBBBKK...",
    ".....KKBBKK.....",
    ".......KK.......",
)
WAYPOINT_ART_SMALL = (
    "..KKKK..",
    ".KBWWBK.",
    "KBWWWWBK",
    ".KBWWBK.",
    "..KKKK..",
)


def clean_icon(rgb: np.ndarray, opaque: np.ndarray):
    """Takes an icon as RGB plus an opacity mask and returns its clean version."""
    if not opaque.any():
        return rgb, opaque
    families = color_families(rgb)
    water = _water(rgb, opaque)
    if _is_drawing(rgb, families, opaque, water):
        return brighten(rgb, opaque)
    pattern = _ground_pattern(families, opaque, water)
    if pattern:
        color, mask = pattern
        return _fill(mask, color), mask
    if water.sum() <= 0.2 * opaque.sum():
        water = np.zeros_like(opaque)
    return _wall(rgb, families, opaque & ~water, water.any())


def is_drawing(rgb: np.ndarray, opaque: np.ndarray) -> bool:
    return bool(opaque.any()) and _is_drawing(rgb, color_families(rgb), opaque, _water(rgb, opaque))


def dungeon_icon(rgb: np.ndarray, opaque: np.ndarray):
    """Like clean_icon, but low walls become a thin line, so that corridors stay open."""
    out, mask = clean_icon(rgb, opaque)
    height, width = opaque.shape
    if not opaque.any() or is_drawing(rgb, opaque) or mask[:height - width - 4].any():
        return out, mask
    shape, solid = _solid_shape(rgb, color_families(rgb), opaque)
    if not np.isin(shape[solid], RAMPS["neutral"]).all():  # doors, passages, water and lava
        return out, mask
    if _ground_pattern(color_families(rgb), opaque, _water(rgb, opaque)):
        return out, mask
    top = solid & ~_shift_down(solid)
    second = _shift_down(top) & solid
    shadow = _shift_down(top | second) & ~top & ~second
    out = np.zeros_like(rgb)
    out[top], out[second], out[shadow] = RAMPS["neutral"][2], RAMPS["neutral"][1], OUTLINE
    return out, top | second | shadow


def forest_icon(height: int, width: int):
    mask = tile_diamond(height, width) & _checkerboard(height, width)
    y, x = np.indices((height, width))
    leaves = mask & (y % 4 == 1) & (x % 4 == 1)
    out = _fill(mask, FOREST[0])
    out[leaves] = FOREST[1]
    return out, mask


def floor_icon(height: int, width: int):
    mask = tile_diamond(height, width) & _checkerboard(height, width)
    return _fill(mask, FLOOR), mask


def half_size(rgb: np.ndarray, opaque: np.ndarray):
    """Shrinks a clean icon for the small map. Lines keep their brightest pixel and patterns stay see-through."""
    height, width = opaque.shape[0] // 2, opaque.shape[1] // 2
    blocks = lambda z: z.reshape(height, 2, width, 2, -1).transpose(0, 2, 1, 3, 4).reshape(height, width, 4, -1)
    shown, colors = blocks(opaque)[..., 0], blocks(rgb)
    luminance = np.where(shown, colors @ (0.3, 0.59, 0.11), -1)
    out = np.take_along_axis(colors, luminance.argmax(-1)[..., None, None], 2)[:, :, 0]
    count = shown.sum(-1)
    checker = (count == 2) & (shown[..., 0] == shown[..., 3])
    pattern = _checkerboard(height, width)
    rows = np.indices((height, width))[0] % 2 == 0
    return out, (count >= 3) | ((count == 2) & ~checker) | (checker & pattern) | ((count == 1) & rows)


def brighten(rgb: np.ndarray, opaque: np.ndarray, outline: bool = True):
    """Keeps a drawing as it is, but brighter and with an optional dark outline."""
    bright = 255 * np.clip((rgb / 255) ** 0.72 * 1.12, 0, 1)
    return _outline(bright.astype(np.uint8), opaque) if outline else (bright.astype(np.uint8), opaque)


def waypoint_icon(height: int, width: int):
    """The new waypoint icon, which does not depend on the original."""
    art = WAYPOINT_ART if width >= 16 else WAYPOINT_ART_SMALL
    rgb, mask = np.zeros((height, width, 3), np.uint8), np.zeros((height, width), bool)
    top, left = height - len(art) , (width - len(art[0])) // 2
    for y, row in enumerate(art):
        for x, code in enumerate(row):
            if code != ".":
                rgb[top + y, left + x], mask[top + y, left + x] = WAYPOINT_COLORS[code], True
    return rgb, mask


def tile_diamond(height: int, width: int) -> np.ndarray:
    """The area of one ground tile: a 2:1 diamond at the bottom of the frame."""
    rows, mask = width // 2, np.zeros((height, width), bool)
    for k in range(rows):
        half = 2 * (k + 1) if k < rows // 2 else 2 * (rows - 1 - k)
        mask[height - rows + k, width // 2 - half:width // 2 + half] = True
    return mask


def color_families(rgb: np.ndarray) -> np.ndarray:
    c = rgb.astype(float)
    r, g, b = c[..., 0], c[..., 1], c[..., 2]
    high, saturation = c.max(-1), _saturation(rgb)
    spread = np.maximum(high - c.min(-1), 1)
    hue = np.where(high == r, (g - b) / spread % 6, np.where(high == g, (b - r) / spread + 2, (r - g) / spread + 4)) * 60
    vivid = (saturation > 0.55) & (high > 70)
    families = np.full(hue.shape, "neutral", dtype="<U7")
    for name, start, end in (("orange", 18, 70), ("green", 70, 170), ("blue", 170, 262), ("purple", 262, 345)):
        families[vivid & (hue >= start) & (hue < end)] = name
    families[vivid & ((hue < 18) | (hue >= 345))] = "red"
    return families


def _is_drawing(rgb, families, opaque, water):
    """Tents, chests, rocks: solid drawings, unlike thin fences and checkerboard walls."""
    count, width = opaque.sum(), opaque.shape[1]
    if _is_passage(families, opaque):
        return False
    interior = opaque & np.logical_and.reduce(_neighbors(opaque))
    dim = (rgb[opaque] @ (0.3, 0.59, 0.11)).mean() < 65 and water.sum() <= 0.2 * count
    return bool((interior.sum() > 0.3 * count and count > 3 * width)
                or (dim and _solid(opaque).sum() > 0.5 * count and count > 1.5 * width))


def _water(rgb, opaque):
    c = rgb.astype(float)
    return opaque & (c[..., 2] > c[..., 0] * 1.35) & (c[..., 2] > c[..., 1] * 1.1)


def _ground_pattern(families, opaque, water):
    """Returns the color and mask of a water, road or paved tile, or None for anything else."""
    height, width = opaque.shape
    diamond, count = tile_diamond(height, width), opaque.sum()
    if (opaque & ~diamond).sum() > width // 2 or _solid(opaque).sum() >= 0.3 * count:
        return None
    if water.sum() > 0.85 * count:
        return WATER, diamond & _checkerboard(height, width)
    if np.isin(families[opaque], ("red", "purple", "green")).any():
        return None
    cover = opaque[diamond].mean()
    if not _solid(opaque).any() and _diagonal_neighbors(opaque)[opaque].mean() < 1.4:
        return DOTS, diamond & _sparse_dots(height, width) if cover > 0.12 else opaque
    return (PAVED, diamond & _checkerboard(height, width)) if cover > 0.36 else None


def _checkerboard(height, width):
    y, x = np.indices((height, width))
    return (x + y) % 2 == 0


def _sparse_dots(height, width):
    y, x = np.indices((height, width))
    return (y % 2 == 0) & ((x + y) % 4 == 0)


def _diagonal_neighbors(opaque):
    p = np.pad(opaque, 1).astype(int)
    return p[:-2, :-2] + p[:-2, 2:] + p[2:, :-2] + p[2:, 2:]


def _shift_down(mask):
    return np.vstack([np.zeros_like(mask[:1]), mask[:-1]])


def _is_passage(families, opaque):
    purple, red = (families[opaque] == "purple").sum(), (families[opaque] == "red").sum()
    return purple >= 3 and purple >= 0.25 * (purple + red)


def _outline(rgb, opaque):
    edge = np.logical_or.reduce(_neighbors(opaque)) & ~opaque
    out = np.where(opaque[..., None], rgb, 0).astype(np.uint8)
    out[edge] = OUTLINE
    return out, opaque | edge


def _wall(rgb, families, opaque, has_water):
    height, width = opaque.shape
    out, mask = _solid_shape(rgb, families, opaque)
    base = (out == RAMPS["neutral"][1]).all(-1) & mask
    if base.sum() > 7 * width and _solid(opaque).sum() < 0.3 * opaque.sum():
        mask = mask & ~(base & ~_checkerboard(height, width))  # large walls let the game show through
    if has_water:
        water = tile_diamond(height, width) & _checkerboard(height, width) & ~mask
        out[water], mask = WATER, mask | water
        return out, mask
    shadow = _shift_down(mask) & ~mask & ~base
    out[shadow] = OUTLINE
    return out, mask | shadow


def _solid_shape(rgb, families, opaque):
    families = _simplify_families(rgb, families.copy(), opaque)
    filled, mask = _close_checkerboard(rgb, opaque)
    for y, x in zip(*np.nonzero(mask & ~opaque)):
        families[y, x] = _most_common(families, opaque, y, x)[0]
    for _ in range(2):
        families = _remove_specks(families, mask)

    luminance = _blur(filled.astype(float) @ (0.3, 0.59, 0.11), mask)
    out = np.zeros_like(rgb)
    for name, ramp in RAMPS.items():
        area, tones = mask & (families == name), np.array(ramp, np.uint8)
        if not area.any():
            continue
        dark, bright = np.percentile(luminance[area], (25, 80))
        if name == "neutral" or bright - dark <= 18:
            out[area] = tones[1]
        else:
            out[area] = tones[np.digitize(luminance[area], (dark, bright), right=True)]
    out[mask & ~_shift_down(mask) & (families == "neutral")] = RAMPS["neutral"][2]
    return out, mask


def _simplify_families(rgb, families, opaque):
    checker = opaque & ~_solid(opaque)
    warm = checker & np.isin(families, ("orange", "red"))
    if warm.any():
        # Saturated reds are lava or fire. Tan and brown are ordinary walls.
        c = rgb.astype(int)
        lava = warm & (_saturation(rgb) > 0.75) & ((c[..., 0] - c[..., 1]) > (c[..., 0] - c[..., 2]) * 0.6)
        families[warm] = "red" if lava.sum() > 0.4 * warm.sum() and warm.sum() > 0.4 * checker.sum() else "neutral"
    families[checker & (families == "green")] = "neutral"
    if _is_passage(families, opaque):
        families[opaque & (families == "red")] = "purple"
    return families


def _close_checkerboard(rgb, opaque):
    """Fills each hole that lies between two opaque pixels with the average of its neighbors."""
    up, down, left, right = _neighbors(opaque)
    holes = ~opaque & ((up & down) | (left & right))
    count = sum(n.astype(int) for n in (up, down, left, right))
    total = sum(np.stack([n * 1.0 for n in _neighbors(np.where(opaque, rgb[..., k], 0))]).sum(0)[..., None] * np.eye(3)[k] for k in range(3))
    average = total / np.maximum(count, 1)[..., None]
    return np.where(holes[..., None], average, rgb).astype(np.uint8), opaque | holes


def _solid(opaque):
    """Pixels of a solid drawing. In a checkerboard, no pixel touches another by a side."""
    return opaque & (sum(n.astype(int) for n in _neighbors(opaque)) >= 2)


def _most_common(families, mask, y, x):
    area = np.s_[max(0, y - 1):y + 2, max(0, x - 1):x + 2]
    names, counts = np.unique(families[area][mask[area]], return_counts=True)
    return names[counts.argmax()], counts.max() / counts.sum()


def _remove_specks(families, mask):
    out = families.copy()
    for y, x in zip(*np.nonzero(mask)):
        name, share = _most_common(families, mask, y, x)
        if share > 0.5:
            out[y, x] = name
    return out


def _blur(values, mask):
    def box(z):
        p = np.pad(z, 1)
        return sum(p[1 + a:p.shape[0] - 1 + a, 1 + b:p.shape[1] - 1 + b] for a in (-1, 0, 1) for b in (-1, 0, 1))
    return box(np.where(mask, values, 0.0)) / np.maximum(box(mask.astype(float)), 1)


def _neighbors(z):
    """The values above, below, left and right of each pixel."""
    p = np.pad(z, 1)
    return p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]


def _saturation(rgb):
    c = rgb.astype(float)
    return (c.max(-1) - c.min(-1)) / np.maximum(c.max(-1), 1)


def _fill(mask, color):
    out = np.zeros((*mask.shape, 3), np.uint8)
    out[mask] = color
    return out
