"""The "clean" automap style: turns an original icon into a readable one.

The original icons draw walls and ground as a checkerboard. That pattern separates
them from objects such as doors and chests, which are drawn solid:
- sparse ground becomes a filled diamond;
- checkerboard walls become solid, with a bright top edge;
- purple passages become green;
- detailed icons keep their colors and get a dark outline;
- the waypoint gets a new icon.
"""
import numpy as np

# Each ramp holds the shadow, the base and the highlight.
RAMPS = {
    "neutral": ((74, 92, 120), (120, 142, 174), (222, 232, 244)),
    "orange": ((150, 92, 20), (240, 170, 40), (255, 222, 120)),
    "red": ((112, 34, 34), (178, 58, 52), (238, 122, 104)),
    "blue": ((30, 62, 120), (52, 108, 190), (120, 178, 240)),
    "green": ((26, 92, 56), (52, 160, 92), (130, 226, 160)),
    "purple": ((20, 120, 66), (52, 200, 112), (150, 245, 184)),  # passages, drawn green
}
GROUND = {"neutral": (52, 68, 92), "blue": (30, 62, 120), "red": (112, 34, 34)}
OUTLINE = (12, 16, 24)
WAYPOINT_COLORS = {"B": (56, 150, 255), "L": (190, 232, 255)}
WAYPOINT_ART = (
    "......B......",
    "....BBBBB....",
    "..BBB.L.BBB..",
    "BBB..LLL..BBB",
    "..BBB.L.BBB..",
    "....BBBBB....",
    "......B......",
)
WAYPOINT_ART_SMALL = (
    "...B...",
    ".BBLBB.",
    "...B...",
)


def clean_icon(rgb: np.ndarray, opaque: np.ndarray):
    """Takes an icon as RGB plus an opacity mask and returns its clean version."""
    if not opaque.any():
        return rgb, opaque
    if is_waypoint(rgb, opaque):
        return waypoint_icon(*opaque.shape)
    families = color_families(rgb)
    ground = _ground_family(families, opaque)
    if ground:
        diamond = tile_diamond(*opaque.shape)
        return _fill(diamond, GROUND[ground]), diamond
    if _is_detailed_icon(rgb, families, opaque):
        return _outline(rgb, opaque)
    return _solid_shape(rgb, families, opaque)


def is_waypoint(rgb: np.ndarray, opaque: np.ndarray) -> bool:
    """The original waypoint is an empty diamond with red, green and blue sides."""
    height, width = opaque.shape
    if width < 8 or not width * 0.8 <= opaque.sum() <= 3 * width or opaque[:height - width // 2 - 2].sum() > 2:
        return False
    inside = tile_diamond(height, width)
    for _ in range(2 if width >= 16 else 1):
        inside &= np.logical_and.reduce(_neighbors(inside))
    if opaque[inside].sum() > 1:
        return False
    colors = rgb[opaque].astype(int)
    vivid = colors.max(1) - colors.min(1) > 50
    return set(np.argmax(colors[vivid], 1)) == {0, 1, 2}


def waypoint_icon(height: int, width: int):
    art = WAYPOINT_ART if width >= 16 else WAYPOINT_ART_SMALL
    rgb, mask = np.zeros((height, width, 3), np.uint8), np.zeros((height, width), bool)
    top, left = height - len(art) - (1 if width >= 16 else 0), (width - len(art[0])) // 2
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


def _ground_family(families, opaque):
    """Returns the family of a road or water tile, or None for anything else."""
    height, width = opaque.shape
    names, counts = np.unique(families[opaque], return_counts=True)
    name, share = names[counts.argmax()], counts.max() / counts.sum()
    diamond, columns = tile_diamond(height, width), np.nonzero(opaque)[1]
    sparse = 0.12 < opaque[diamond].mean() < 0.62 and _solid(opaque).sum() < opaque.sum() * 0.6
    inside = (opaque & ~diamond).sum() <= width // 4
    centered = np.ptp(columns) + 1 > width * 0.7 and abs(columns.mean() - (width - 1) / 2) < width * 0.12
    return str(name) if name in GROUND and share > 0.85 and sparse and inside and centered else None


def _is_detailed_icon(rgb, families, opaque):
    """Chests, shrines, anvils: solid drawings with vivid or very bright parts."""
    if _is_passage(families, opaque) or opaque.sum() <= opaque.shape[1] * 3:
        return False
    colors = rgb[opaque].astype(int)
    vivid = ((families[opaque] != "neutral") & (colors.max(1) > 120)).mean()
    solid = _solid(opaque).sum() > opaque.sum() * 0.55
    return bool(solid and _saturation(rgb)[opaque].mean() > 0.2 and (vivid > 0.12 or np.percentile(colors.max(1), 98) > 215))


def _is_passage(families, opaque):
    purple, red = (families[opaque] == "purple").sum(), (families[opaque] == "red").sum()
    return purple >= 3 and purple >= 0.25 * (purple + red)


def _outline(rgb, opaque):
    edge = np.logical_or.reduce(_neighbors(opaque)) & ~opaque
    out = np.where(opaque[..., None], rgb, 0).astype(np.uint8)
    out[edge] = OUTLINE
    return out, opaque | edge


def _solid_shape(rgb, families, opaque):
    height, width = opaque.shape
    families = _simplify_families(rgb, families.copy(), opaque)
    filled, mask = _close_checkerboard(rgb, opaque)
    for y, x in zip(*np.nonzero(mask & ~opaque)):
        families[y, x] = _most_common(families, opaque, y, x)[0]
    for _ in range(2):
        families = _remove_specks(families, mask)

    luminance = _blur(filled.astype(float) @ (0.3, 0.59, 0.11), mask)
    low = not mask[:height - width - 1].any()  # walls are low; trees and statues are tall
    out = np.zeros_like(rgb)
    for name, ramp in RAMPS.items():
        area, tones = mask & (families == name), np.array(ramp, np.uint8)
        if not area.any():
            continue
        dark, bright = np.percentile(luminance[area], (25, 80))
        if (name == "neutral" and low) or bright - dark <= 18:
            out[area] = tones[1]
        else:
            out[area] = tones[np.digitize(luminance[area], (dark, bright), right=True)]
    above = np.vstack([np.zeros((1, width), bool), mask[:-1]])
    out[mask & ~above & (families == "neutral")] = RAMPS["neutral"][2]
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
