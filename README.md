# mod-d2r

A personal, offline mod for the original Diablo II: Lord of Destruction.

## Demo

Screenshots of the mod in version 1.14d.

**Follow a target.** The arrow, the distance and the line on the automap follow the way on foot, over the bridges.

![An arrow and a line lead over a bridge to the Spider Cavern, 704 m away](demo/route-on-foot.png)

**Reveal the area and pick a target.** The whole Spider Forest is revealed, and the arrow points to Kurast Docks.

![The revealed Spider Forest, with an arrow to Kurast Docks](demo/target-arrow.png)

**Parchment automap.** The first image is an early version with plain shapes. The second one is the current style.

| Early version | Now |
|---|---|
| ![The forest and the rivers as plain shapes](demo/forest-before.png) | ![The same forest as a parchment map](demo/forest-parchment.png) |

The floor of a cave fills in as you explore it, or all at once with the Target Finder.

![The Spider Cavern on the parchment map](demo/cave-parchment.png)

**A menu in the game.** F12 changes every setting. Behind it are the area level, the experience, and the numbers of life and mana.

![The menu of the Target Finder over a snowy Spider Forest](demo/menu.png)

**Christmas theme.** Santa hats, falling snow, a string of lights, and snow on the bar. The potions that you carry are at the bottom left.

![Townspeople with Santa hats, under a string of lights](demo/christmas-hats.png)

## Components

| Component | What it does | Status |
|---|---|---|
| [Map Target](plugins/map-target/README.md) | Locks a place on the automap and shows an on-screen indicator to it | For Resurrected only; must be rewritten for the original game |
| [Target Finder](plugins/target-finder/README.md) | Reveals the automap of the current area, shows an arrow to the target or the area you pick, organizes the potions, the gold and the backpack, and says which items to keep or sell; filters the names of the items on the ground; uses skills and a town portal with one key; makes the stamina last longer and the Horadric Cube larger; shows the area level and the experience, has icons on the automap, a menu in the game and a Christmas theme | For 1.14d; works in the running game |
| [Automap tool](tools/automap/README.md) | Redraws the automap as a parchment map | Parchment style works in 1.14d; chests and mini map not checked yet |

![Map Target in a simulated scene](docs/images/map-target-simulated.png)

## Layout

```
plugins/   D2RLoader plugins (C++20), each with its source, tests and build script
tools/     Python tools that generate mod files
demo/      Screenshots of the mod in the game
dist/      Built files, ready to install
docs/      Images for the documentation
```

## Game files

Do not commit files extracted from the game, or images made from them, except screenshots of the mod in `demo/`. They belong to Blizzard Entertainment.

## Credits

The loot filter of Target Finder follows the idea of [d2lootfilter](https://github.com/dschu012/d2lootfilter). It uses no code of it.

Its icons come from [game-icons.net](https://game-icons.net) under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). Icons made by Lorc, Delapouite and Caro Asercion; [the list](plugins/target-finder/icons/README.md) says who made each one. They were made smaller and recolored.

Map Target uses the [D2RLoader Plugin SDK](https://github.com/D2RLoader/PluginSDK) under the [MIT license](THIRD_PARTY_NOTICES.txt).

This is a fan project. It is not affiliated with or endorsed by Blizzard Entertainment.
