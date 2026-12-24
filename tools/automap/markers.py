"""Bright markers for the places that the player can use: exits, chests, shrines and quest objects."""
import numpy as np

import clean_style as base

COLORS = {"K": (12, 12, 14), "W": (252, 252, 252), "G": (24, 252, 0), "D": (0, 132, 0),
          "Y": (252, 212, 60), "O": (212, 132, 28), "B": (108, 60, 24), "R": (220, 40, 32)}
HALO = (252, 236, 140)

# Every marker has a large and a small drawing.
ARROW = ((
    "...KKKKK...",
    "...KWGGK...",
    "...KWGGK...",
    "KKKKWGGKKKK",
    "KWWWGGGGGDK",
    ".KWGGGGGDK.",
    "..KWGGGDK..",
    "...KGGDK...",
    "....KGK....",
    ".....K....."), (
    "..KKK..",
    "KKWGKKK",
    "KWGGGGK",
    ".KGGGK.",
    "..KGK..",
    "...K..."))
CHEST = ((
    "..KKKKKKKK..",
    ".KYYYYYYYOK.",
    "KYOOOOOOOOBK",
    "KYBBBBBBBBBK",
    "KKKKKWWKKKKK",
    "KYOOKYYKOOBK",
    "KYOOOKKOOOBK",
    "KYBBBBBBBBBK",
    ".KKKKKKKKKK."), (
    ".KKKKK.",
    "KYYYYOK",
    "KKKWKKK",
    "KOOOOBK",
    ".KKKKK."))
LOOT = ((
    "..KKK..",
    ".KWYOK.",
    "KWYYYOK",
    "KYYYOBK",
    ".KOOBK.",
    "..KKK.."), (
    ".KK.",
    "KWYK",
    "KYOK",
    ".KK."))
QUEST = ((
    "..KKKKKK..",
    ".KYYYYYYK.",
    "KYRRRRRRYK",
    "KYRRWWRRYK",
    "KYRRWWRRYK",
    "KYRRWWRRYK",
    "KYRRRRRRYK",
    "KYRRWWRRYK",
    "KYRRRRRRYK",
    ".KYYYYYYK.",
    "..KYYYYK..",
    "...KYYK...",
    "....KK...."), (
    ".KKKK.",
    "KRWWRK",
    "KRWWRK",
    "KRRRRK",
    "KRWWRK",
    ".KRRK.",
    "..KK.."))


def marker_icon(art: tuple, height: int, width: int):
    """Centers a marker on the ground tile."""
    drawing = art[0] if width >= 16 else art[1]
    return _place(drawing, height, width, max(height - width // 4 - len(drawing) + 2, 0), (width - len(drawing[0])) // 2)


def exit_icon(icon, passage: np.ndarray):
    """Puts an arrow over an exit. `passage` is the part of the icon that the original paints as the way through."""
    rgb, opaque = icon
    height, width = opaque.shape
    drawing = ARROW[0] if width >= 16 else ARROW[1]
    y, x = np.nonzero(passage if passage.any() else opaque)
    if len(y) == 0:
        return icon
    top = np.clip(y.min() - len(drawing) + 2, 0, height - len(drawing))
    left = np.clip(round(x.mean() - len(drawing[0]) / 2), 0, width - len(drawing[0]))
    return over(icon, _place(drawing, height, width, top, left))


def add_halo(icon):
    """A light ring around an object that the player can use."""
    rgb, opaque = icon
    ring = np.logical_or.reduce(base.neighbors(opaque)) & ~opaque
    out = rgb.copy()
    out[ring] = HALO
    return out, opaque | ring


def over(under, top):
    return np.where(top[1][..., None], top[0], under[0]).astype(np.uint8), under[1] | top[1]


def _place(drawing, height, width, top, left):
    rgb, mask = np.zeros((height, width, 3), np.uint8), np.zeros((height, width), bool)
    for y, row in enumerate(drawing):
        for x, code in enumerate(row):
            if code != ".":
                rgb[top + y, left + x], mask[top + y, left + x] = COLORS[code], True
    return rgb, mask
