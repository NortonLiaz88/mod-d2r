# Automap tool

Rebuilds the automap icons (`MaxiMap.dc6` and `MaxiMapS.dc6`) of Diablo II: Lord of Destruction in a clean style:

- walls and fences become light tan, with a bright top edge;
- roads become faint dots, and bridges and paved floors a dense pattern;
- water becomes a blue pattern that lets the game show through;
- tents, chests, shrines and other drawings keep their colors, but brighter;
- passages become green;
- the waypoint gets a new icon.

The small sheet (`MaxiMapS.dc6`) only gets brighter colors and the new waypoint.

![Style preview](../../docs/images/automap-styles.png)

The preview shows the early concept of each style. The tool builds only the clean style, which has changed since then, and it does not fill
the floor of dungeons yet: that also needs changes to `automap.txt`.

## Use

Requires Python 3.10+ with `numpy`. `preview_styles.py` also needs `Pillow`.

1. Extract these files from your own game with [Ladik's MPQ Editor](http://www.zezula.net/en/mpq/main.html),
   and put them together in one `data` folder:
   - from `d2exp.mpq`: `data/global/ui/automap/`
   - from `d2data.mpq`: `data/global/palette/act1/pal.dat`
2. Check that the game loads these icons, by changing only the waypoint:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --name waypoint-test --waypoint-only
   ```
3. Build the full style:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR
   ```
4. Copy the created `data` folder into a **copy** of the game folder and start `Game.exe -direct`, offline.
   Delete that `data` folder to go back to the original map.

The waypoint test works in the original game, version 1.14d. The full style has not been checked there yet.

Icons can only use the palette colors that every act shares, so the final colors differ slightly from the preview.

## Test

```bash
python3 -m unittest discover tests
```
