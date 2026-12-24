"""The "parchment" automap style: an old map drawn in ink, in the colors of Diablo II.

Every floor tile gets a piece of parchment, so the land reads as one sheet:
- water is dark, with drawn waves and an ink shore;
- roads are worn brown trails, and bridges are planks;
- forests are small drawn trees;
- walls are dark with ink edges, and cliffs and tall buildings are engraved;
- tents, chests, shrines and other drawings of the game keep their colors.
"""
import numpy as np

import clean_style as base

INK = (20, 16, 16)
LAND = ((140, 124, 80), (148, 128, 100), (140, 112, 56))  # paper, light fiber, stain
TRAIL = ((116, 100, 60), (92, 68, 36))
WATER = ((52, 88, 92), (88, 140, 144), (52, 56, 60))  # surface, wave, shore shadow
PLANKS = ((176, 136, 72), (92, 68, 36))
WALL = ((176, 136, 72), (84, 56, 36))
ENGRAVING = ((56, 40, 28), (92, 68, 36), (140, 100, 64), (192, 160, 128))
TREE_COLORS = {"K": INK, "L": (88, 120, 48), "G": (56, 92, 36), "D": (32, 60, 24), "T": (84, 56, 36)}
TREES = (
    ("....KKKK....",
     "..KKLLGGKK..",
     ".KLLGLGGGDK.",
     "KLGGGGGLGDDK",
     "KGGLGGGGDDDK",
     "KGGGGDGGDDDK",
     ".KKGDDDDDKK.",
     "...KKTTKK...",
     "....KTTK....",
     ".....KK....."),
    (".....KK.....",
     "...KKLLKK...",
     "..KLLGGGDK..",
     ".KLGGLGGDDK.",
     ".KGGGGGDDDK.",
     "..KGDGDDDK..",
     "...KKTTKK...",
     "....KTTK....",
     ".....KK....."),
)


def land_icon(variant: int, height: int, width: int):
    """One tile of parchment. The variants have different stains, so that no pattern shows."""
    diamond = base.tile_diamond(height, width)
    rng = np.random.default_rng(variant)
    noise = rng.random((height, width))
    out = base.fill(diamond, LAND[0])
    out[diamond & (noise < 0.1)] = LAND[1]
    out[diamond & (noise > 0.93)] = LAND[2]
    return out, diamond


def tree_icon(variant: int, height: int, width: int):
    art = TREES[variant % 2]
    if variant % 4 >= 2:
        art = [row[::-1] for row in art]
    out, mask = np.zeros((height, width, 3), np.uint8), np.zeros((height, width), bool)
    top, left = height - 2 - len(art), (width - len(art[0])) // 2
    for y, row in enumerate(art):
        for x, code in enumerate(row):
            if code != ".":
                out[top + y, left + x], mask[top + y, left + x] = TREE_COLORS[code], True
    return out, mask


def draw_icon(number: int, rgb: np.ndarray, opaque: np.ndarray, is_tree: bool, is_floor: bool):
    """Draws one icon. Floor icons get parchment below them, because the game shows one floor icon per tile."""
    height, width = opaque.shape
    if is_tree:
        return tree_icon(number, height, width)
    if not opaque.any():
        return rgb, opaque
    under = land_icon(number, height, width) if is_floor else (np.zeros_like(rgb), np.zeros_like(opaque))
    families, water = base.color_families(rgb), base.find_water(rgb, opaque)
    if base.is_drawing(rgb, opaque):
        return over(under, base.brighten(rgb, opaque))
    pattern = base.ground_pattern(families, opaque, water)
    if is_floor and water.sum() > 0.2 * opaque.sum():
        return over(_shore(under, water), _planks(opaque & ~water))
    if pattern and pattern[0] == base.DOTS:
        return over(under, _trail(opaque))
    if pattern:
        return over(under, _planks(base.tile_diamond(height, width)))
    return over(under, _wall(rgb, families, opaque))


def small_icon(icon, is_floor: bool):
    """Shrinks a large icon for the mini map. Each pixel is the average of the four that it replaces."""
    rgb, opaque = icon
    height, width = opaque.shape[0] // 2, opaque.shape[1] // 2
    count = opaque.reshape(height, 2, width, 2).sum((1, 3))
    total = (rgb * opaque[..., None].astype(int)).reshape(height, 2, width, 2, 3).sum((1, 3))
    top = (total // np.maximum(count, 1)[..., None]).astype(np.uint8), count >= 2
    return over(land_icon(0, height, width), top) if is_floor else top


def see_through(icon):
    """Drops every other pixel of the flat areas, so that the game shows through them. Ink stays whole."""
    rgb, mask = icon
    flat = np.zeros_like(mask)
    for color in (*LAND, *TRAIL, *WATER, PLANKS[0]):
        flat |= (rgb == color).all(-1)
    return rgb, mask & ~(flat & ~base.checkerboard(*mask.shape))


def over(under, top):
    return np.where(top[1][..., None], top[0], under[0]).astype(np.uint8), under[1] | top[1]


def _shore(under, water):
    """Turns the part of the tile where the original draws water dots into a river with an ink shore."""
    out, diamond = under[0].copy(), under[1]
    near, area = _spread(water), np.maximum(_spread(diamond), 1e-6)
    density = near / area
    wet = diamond & (density > 0.55 * density[water].mean())
    y, x = np.indices(wet.shape)
    out[wet] = WATER[0]
    out[wet & (y % 4 == 2) & ((x + 4 * (y // 4 % 2)) % 8 < 4)] = WATER[1]
    dry = diamond & ~wet
    shore = wet & np.logical_or.reduce(base.neighbors(dry))
    out[wet & base.shift_down(shore) & ~shore] = WATER[2]
    out[shore] = INK
    return out, diamond


def _trail(opaque):
    height, width = opaque.shape
    diamond = base.tile_diamond(height, width)
    y, x = np.indices(opaque.shape)
    mask = (diamond & ((x + 2 * y) % 5 != 0)) if opaque[diamond].mean() > 0.12 else opaque
    out = base.fill(mask, TRAIL[0])
    out[mask & ((3 * x + y) % 7 == 0)] = TRAIL[1]
    return out, mask


def _planks(opaque):
    if not opaque.any():
        return np.zeros((*opaque.shape, 3), np.uint8), opaque
    _, mask = base.close_checkerboard(np.zeros((*opaque.shape, 3), np.uint8), opaque)
    y, x = np.indices(opaque.shape)
    out = base.fill(mask, PLANKS[0])
    out[mask & ((x + 2 * y) % 6 < 2)] = PLANKS[1]
    return out, mask


def _wall(rgb, families, opaque):
    height, width = opaque.shape
    shape, mask = base.solid_shape(rgb, families, opaque)
    neutral = mask & np.logical_or.reduce([(shape == tone).all(-1) for tone in base.RAMPS["neutral"]])
    out = shape.copy()
    if mask[:height - width - 2].any():  # tall: cliffs, towers, statues
        light = base.blur(base.close_checkerboard(rgb, opaque)[0].astype(float) @ (0.3, 0.59, 0.11), mask)
        if neutral.any():
            steps = np.percentile(light[neutral], (25, 55, 85))
            out[neutral] = np.array(ENGRAVING, np.uint8)[np.digitize(light[neutral], steps)]
        edge = mask & ~base.shift_down(mask)
        out[edge & neutral] = ENGRAVING[3]
        return base.add_outline(out, mask)
    top = mask & ~base.shift_down(mask)
    out[neutral], out[top & neutral] = WALL[1], WALL[0]
    return base.add_outline(out, mask)


def _spread(mask):
    """How much of the mask lies around each pixel."""
    weights = np.exp(-np.arange(-6, 7) ** 2 / 8)
    padded = np.pad(mask.astype(float), 6)
    padded = np.apply_along_axis(np.convolve, 0, padded, weights, "same")
    padded = np.apply_along_axis(np.convolve, 1, padded, weights, "same")
    return padded[6:-6, 6:-6]
