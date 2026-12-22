# Automap tool

Rebuilds the automap icons (`MaxiMap.dc6` and `MaxiMapS.dc6`) in a clean style:

- checkerboard walls become solid, with a bright top edge;
- roads and water become filled tiles;
- passages become green and doors stay orange;
- the waypoint gets a new icon;
- detailed icons, such as shrines, keep their colors and get an outline.

![Style preview](../../docs/images/automap-styles.png)

The preview shows the goal for each style. The tool builds only the clean style so far, and it does not fill
the floor of dungeons yet: that also needs changes to `automap.txt`.

## Use

Requires Python 3.10+ with `numpy`. `preview_styles.py` also needs `Pillow`.

1. Extract these files from your own game, for example with [CascView](http://www.zezula.net/en/casc/main.html)
   or [cascextract](https://github.com/eezstreet/cascextract), and keep their folders:
   - `data/global/ui/automap/`
   - `data/global/palette/act1/pal.dat`
   - `data/global/dataversionbuild.txt`
2. Check that the game uses these icons, by changing only the waypoint:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR --name WaypointTest --waypoint-only
   ```
3. Build the full style:
   ```bash
   python3 build_mod.py EXTRACTED_DIR OUTPUT_DIR
   ```
4. Copy the created folder to `<D2R folder>/mods/` and start the game with `-mod CleanMap`.

Icons can only use the game's palette, so the final colors differ slightly from the preview.

## Test

```bash
python3 -m unittest discover tests
```
