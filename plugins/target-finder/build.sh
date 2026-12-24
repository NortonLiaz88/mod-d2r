#!/usr/bin/env bash
# Tests and builds the plugin on Linux or WSL, then copies it to dist/.
# Requires g++-mingw-w64-i686, and wine with 32-bit support for the tests.
set -euo pipefail
cd "$(dirname "$0")"
OUTPUT=../../dist/target-finder
mkdir -p build "$OUTPUT"
FLAGS=(-std=c++20 -O2 -Wall -Wextra -Wno-cast-function-type -static)

echo "== Fake game tests"
for test in reveal_test targets_test potions_test backpack_test hints_test christmas_test hats_test tree_lights_test menu_test status_test loot_test map_icons_test shortcuts_test cube_test; do
	i686-w64-mingw32-g++ "${FLAGS[@]}" "tests/$test.cpp" -o "build/$test.exe"
	if command -v wine >/dev/null; then
		WINEDEBUG=-all wine "build/$test.exe"
	else
		echo "skipped: wine is not installed"
	fi
done

echo "== Windows DLL"
i686-w64-mingw32-g++ "${FLAGS[@]}" -shared -s src/target_finder.cpp src/version_proxy.cpp src/version.def \
	-Wl,--enable-stdcall-fixup -o build/version.dll
cp build/version.dll target-finder.ini "$OUTPUT/"
sha256sum "$OUTPUT/version.dll"
