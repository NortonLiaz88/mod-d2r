"""Shows more objects on the automap, by changing the AutoMap field of objects.bin."""
import csv
import io
import struct

RECORD_SIZE, AUTOMAP_OFFSET = 448, 444
# Values of the OperateFn column of objects.txt, which says what an object does when the player clicks it.
LOOT = {4, 19, 20, 26, 51, 68}  # chests, armor stands, weapon racks, bookshelves, stashes, evil urns
QUESTS = {10, 24, 25, 33, 49}  # Cain's gibbet, tainted sun altar, staff orifice, Wirt's body, Hellforge
EXITS = {43, 66, 70, 71, 73}  # Duriel's lair and the Act 5 portals


def show_objects(table: bytes, text: bytes, chest: int, loot: int, quest: int, exit_: int) -> bytes:
    """Gives an icon to the useful objects that have none. Objects that already have an icon keep it."""
    rows = [row for row in csv.DictReader(io.StringIO(text.decode("latin-1")), delimiter="\t") if row["Name"] != "Expansion"]
    count = struct.unpack_from("<I", table)[0]
    if count != len(rows) or len(table) != 4 + count * RECORD_SIZE:
        raise ValueError("objects.bin and objects.txt do not come from the same game version")
    out = bytearray(table)
    for number, row in enumerate(rows):
        position = 4 + number * RECORD_SIZE + AUTOMAP_OFFSET
        icon, action = int(row["AutoMap"] or 0), int(row["OperateFn"] or 0)
        if struct.unpack_from("<I", table, position)[0] != icon:
            raise ValueError("objects.bin and objects.txt do not come from the same game version")
        if icon:
            continue
        if action in LOOT:
            icon = chest if "chest" in row["Name"].lower() else loot
        elif action in QUESTS:
            icon = quest
        elif action in EXITS:
            icon = exit_
        struct.pack_into("<I", out, position, icon)
    return bytes(out)
