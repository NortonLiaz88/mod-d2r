# Automap tool

Rebuilds the automap icons (`MaxiMap.dc6` and `MaxiMapS.dc6`) of Diablo II: Lord of Destruction.

The default style is an old parchment map, drawn in ink:

- every floor tile gets a piece of parchment, through new rows in `automap.bin`;
- water is dark, with waves and an ink shore, and roads are worn brown trails;
- bridges and paved floors are planks, and forests are small trees;
- walls are dark with ink edges, and cliffs and tall buildings are engraved;
- tents, chests, shrines and other drawings keep their colors, but brighter;
- every exit has a green arrow above it, doors are orange, and the waypoint has a new icon;
- shrines, wells, the stash and quest objects have a light ring;
- chests, smaller loot and more quest objects also show on the map, through `objects.bin`.

An opened chest stays on the map. The markers are in `markers.py` and the list of objects is in `objects_table.py`.

Areas with lava or an abyss (Arcane Sanctuary, most of Act 4, some of Act 5) get no parchment,
because the table does not tell their ground from their empty tiles.

`--see-through` lets the game show through the full-screen map. The mini map always stays solid.
`--style clean` builds the previous style, with thin colored lines.

![Style preview](../../docs/images/automap-styles.png)

The preview shows the early concept of each style. Both styles that the tool builds have changed since then.

## Use

Requires Python 3.10+ with `numpy`. `preview_styles.py` also needs `Pillow`.

1. Extract these files from your own game with [Ladik's MPQ Editor](http://www.zezula.net/en/mpq/main.html),
   and put them together in one `data` folder:
   - from `d2exp.mpq`: `data/global/ui/automap/` and `data/global/excel/automap.txt`
   - from `Patch_D2.mpq` (optional, to show chests): `data/global/excel/objects.bin` and `objects.txt`
   - from `d2data.mpq`: `data/global/palette/act1/pal.dat`
2. Check that the game loads these icons, by changing only the waypoint:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --name waypoint-test --waypoint-only
   ```
3. Build the map:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR
   ```
4. Copy the created `data` folder into a **copy** of the game folder and start `Game.exe -direct`, offline.
   Delete that `data` folder to go back to the original map.

The waypoint test works in the original game, version 1.14d. The clean style also loads there.
The parchment style and its floors also work there. The markers, the chests and the mini map have not been checked yet.

The game saves the explored map with each character. Places explored before you install the mod get their floor
when you walk through them again.

Icons can only use the palette colors that every act shares, so the final colors differ slightly from the preview.

## Test

```bash
python3 -m unittest discover tests
```
