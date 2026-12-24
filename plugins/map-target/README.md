# Map Target

A D2RLoader plugin that locks a place on the automap and shows an on-screen indicator to it.

**This version is for Diablo II: Resurrected only.** The original game cannot load it.

It passes its tests in a simulated game. It has not been tested in Diablo II: Resurrected yet.

## Install

1. Back up your saves.
2. Install [D2RLoader](https://d2rloader.net) 1.4.2 or newer.
3. Copy `dist/d2rl-map-target.dll` to `<D2R folder>/d2rloader/plugins/`.
4. Start the game through D2RLoader with an offline character.

## Use

- **Lock:** open the automap, point at a place and press the **middle mouse button** or **F9**.
- **Clear:** point at the target again, or press the key with the automap closed. Arriving also clears it.
- **Rebind:** Options > Controls > Map Target.

| Color | Target |
|---|---|
| Blue | Waypoint |
| Green | Exit |
| Gold | Any other place |

The pointer snaps to a nearby waypoint or exit.

## Limits

- The arrow points in a straight line. It does not route around walls.
- Snapping only finds waypoints and exits that the game has already loaded. Elsewhere it locks the exact point.
- The indicator hides when you take stairs or a portal to another area, and returns when you come back.

## Build

`./build.sh` downloads the SDK, runs the tests and builds the DLL into `dist/`. It runs on Linux or WSL.
Sizes, colors and distances are at the top of `src/map_target.cpp`.
