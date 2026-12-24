# Target Finder

A plugin for the original Diablo II: Lord of Destruction, version 1.14d, in single player.

This first version reveals the whole automap of the area where you are, with its exits, waypoint, chests and quest objects.
The next versions will let you pick a target and follow an arrow to it.

It loads into the real `Game.exe` and passes its tests with a fake game. It has not been tested in a running game yet.

## Install

1. Back up your saves (`Saved Games\Diablo II`). The game saves the revealed map with the character.
2. Copy `version.dll` and `target-finder.ini` from `dist/target-finder/` to the folder of `Game.exe`.
   If that folder already has a `version.dll`, stop: it belongs to another mod.
3. Start the game as usual. "Target Finder loaded." appears when you enter a game.

To uninstall, delete both files.

## Use

Press **F11** to reveal the current area. `target-finder.ini` changes the key, or reveals each area when you enter it.

If something goes wrong, `target-finder.log`, in the same folder, says what happened.

## How it works

`Game.exe` loads `version.dll` from its own folder before the one in Windows. The plugin passes the original functions on to
Windows, and changes no file of the game. In memory, it replaces only the pointer to `PeekMessageA`, to run once in
each turn of the main loop.

It turns itself off if `Game.exe` is not version 1.14d, and it never reveals the map in a network game.

The addresses in `src/game.h` were checked in the disassembly of `Game.exe` 1.14.3.71.
Most were first found in [d2bs](https://github.com/noah-/d2bs/blob/master/D2Ptrs.h).

## Build

`./build.sh` runs the test and builds the DLL into `dist/target-finder/`. It runs on Linux or WSL.
