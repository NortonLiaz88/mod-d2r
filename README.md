# mod-d2r

A personal, offline mod for the original Diablo II: Lord of Destruction.

| Component | What it does | Status |
|---|---|---|
| [Map Target](plugins/map-target/README.md) | Locks a place on the automap and shows an on-screen indicator to it | For Resurrected only; must be rewritten for the original game |
| [Target Finder](plugins/target-finder/README.md) | Reveals the automap of the current area and shows an arrow to the target or the area you pick | For 1.14d; revealing and the arrow work in the running game, the way on foot around walls is not tested there yet |
| [Automap tool](tools/automap/README.md) | Redraws the automap as a parchment map | Parchment style works in 1.14d; markers, chests and mini map not checked yet |

![Map Target in a simulated scene](docs/images/map-target-simulated.png)

## Layout

```
plugins/   D2RLoader plugins (C++20), each with its source, tests and build script
tools/     Python tools that generate mod files
dist/      Built files, ready to install
docs/      Images for the documentation
```

## Game files

Do not commit files extracted from the game, or images made from them. They belong to Blizzard Entertainment.

## Credits

Map Target uses the [D2RLoader Plugin SDK](https://github.com/D2RLoader/PluginSDK) under the [MIT license](THIRD_PARTY_NOTICES.txt).

This is a fan project. It is not affiliated with or endorsed by Blizzard Entertainment.
