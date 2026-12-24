# Target Finder

A plugin for the original Diablo II: Lord of Destruction, version 1.14d, in single player.

It reveals the whole automap of the area where you are, with its exits, waypoint, chests and quest objects.
It also lets you pick a target in that area and follow an arrow to it.

Revealing the map works in the running game. The arrow passes its tests with a fake game, but has not been tested in a
running game yet.

## Install

1. Back up your saves (`Saved Games\Diablo II`). The game saves the revealed map with the character.
2. Copy `version.dll` and `target-finder.ini` from `dist/target-finder/` to the folder of `Game.exe`.
   If that folder already has a `version.dll`, stop: it belongs to another mod.
3. Start the game as usual. "Target Finder loaded." appears when you enter a game.

To uninstall, delete both files.

## Use

| Key | Action |
| --- | --- |
| F11 | Reveal the automap of the current area |
| F9 | Go to the next target of the current area |
| Shift + F9 | Hide the arrow |

The targets come in this order: quest objects, exits, waypoint, bosses with a fixed place, special chests.
In each group, the first one is the closest to where you were when you first pressed the key in that area.

The arrow turns around your character and shows the name and the distance. When the target is close, the arrow points down
at it. If the automap is open, it shows a line to the target. The arrow points in a straight line, not along the path.

`target-finder.ini` changes the keys, or reveals each area when you enter it.

If something goes wrong, `target-finder.log`, in the same folder, says what happened.

## How it works

`Game.exe` loads `version.dll` from its own folder before the one in Windows. The plugin passes the original functions on to
Windows, and changes no file of the game. In memory, it replaces two things: the pointer to `PeekMessageA`, to run once in
each turn of the main loop, and one call in the function that draws a frame, to draw the arrow under the game's panels.

It turns itself off if `Game.exe` is not version 1.14d, and it never reveals the map or lists targets in a network game.

The addresses in `src/game.h` were checked in the disassembly of `Game.exe` 1.14.3.71.
Most were first found in [d2bs](https://github.com/noah-/d2bs/blob/master/D2Ptrs.h).

## Build

`./build.sh` runs the tests and builds the DLL into `dist/target-finder/`. It runs on Linux or WSL.
