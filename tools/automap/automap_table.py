"""Reads automap.txt, which links map tiles to icons, and writes the automap.bin that the game loads."""
import csv
import io
import struct

HEADER = ("LevelName", "TileName", "Style", "StartSequence", "EndSequence")
RECORD = struct.Struct("<16s8sbbbx4i")
LAST_SEQUENCE = 63
FLOOR_STYLES = range(8)
ALL_STYLES = tuple(style for style in range(64) if style != 30)  # style 30 can be an empty tile

# Levels where walls surround the floor. The original map leaves their floor empty.
DUNGEONS = ("1 Catacombs", "1 Crypt", "1 Barracks", "1 Jail", "1 Cave", "1 Cathedral", "2 Harem", "2 Basement", "2 Lair",
            "2 Tomb", "2 Sewer", "3 Spider", "3 Sewer", "3 Dungeon", "5 Ice", "5 Temple")
# Levels with lava or an abyss. The table does not tell their ground from their empty tiles.
WITHOUT_GROUND = ("2 Arcane", "4 Mesa", "4 Lava", "5 Lava", "5 Baal")


def read_table(data: bytes) -> list:
    """Returns one tuple per row: level, tile, style, first sequence, last sequence, icon numbers, icon labels."""
    lines = list(csv.reader(io.StringIO(data.decode("latin-1")), delimiter="\t"))
    if not lines or tuple(lines[0][:5]) != HEADER:
        raise ValueError("not an automap.txt file")
    rows = []
    for line in lines[1:]:
        if len(line) < 13 or not line[2]:  # the "Expansion" separator
            continue
        cells = tuple(int(line[i] or -1) for i in (6, 8, 10, 12))
        rows.append((line[0], line[1], int(line[2]), int(line[3]), int(line[4]), cells, tuple(line[i] for i in (5, 7, 9, 11))))
    return rows


def write_bin(rows: list) -> bytes:
    records = [RECORD.pack(level.encode("latin-1"), tile.encode("latin-1"), style, first, last, *cells)
               for level, tile, style, first, last, cells, _ in rows]
    return struct.pack("<I", len(records)) + b"".join(records)


def add_floors(rows: list, icons: tuple, levels, styles) -> list:
    """Gives a floor icon to every plain floor tile of the levels. Tiles that already have an icon keep it.

    With more than one icon (up to four), the game picks one at random for each tile.
    """
    cells = (tuple(icons) + (-1,) * 4)[:4]
    labels = tuple("Floor" if cell >= 0 else "" for cell in cells)
    out = []
    for k, row in enumerate(rows):
        out.append(row)
        level = row[0]
        if level in levels and (k + 1 == len(rows) or rows[k + 1][0] != level):  # keep each level's rows together
            for style in styles:
                for first, last in _free_sequences(rows, level, style):
                    out.append((level, "fl", style, first, last, cells, labels))
    return out


def icon_uses(rows: list) -> dict:
    """Maps each icon number to the set of (level, label) pairs that use it."""
    uses = {}
    for level, _, _, _, _, cells, labels in rows:
        for cell, label in zip(cells, labels):
            if cell >= 0:
                uses.setdefault(cell, set()).add((level, label))
    return uses


def floor_icons(rows: list) -> set:
    """The icons that the game draws as floor in levels with ground."""
    return {cell for level, tile, _, _, _, cells, _ in rows if tile == "fl" and level not in WITHOUT_GROUND for cell in cells}


def _free_sequences(rows, level, style):
    taken = set()
    for row_level, tile, row_style, first, last, _, _ in rows:
        if (row_level, tile, row_style) == (level, "fl", style):
            taken.update(range(max(first, 0), (LAST_SEQUENCE if last < 0 else last) + 1))
    start = None
    for sequence in range(LAST_SEQUENCE + 2):
        free = sequence <= LAST_SEQUENCE and sequence not in taken
        if free and start is None:
            start = sequence
        elif not free and start is not None:
            yield start, sequence - 1
            start = None
