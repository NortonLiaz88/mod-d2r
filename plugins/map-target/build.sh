#!/usr/bin/env bash
# Tests and builds the plugin on Linux or WSL, then copies the DLL to dist/.
# Requires git, g++ and g++-mingw-w64-x86-64 (Ubuntu: sudo apt install g++ g++-mingw-w64-x86-64).
# Set D2RL_SDK to use an existing SDK checkout.
set -euo pipefail
cd "$(dirname "$0")"

SDK_COMMIT=0b8f35a75278d2c83b499c06bb6641fd69c3e8b5
SDK="${D2RL_SDK:-build/sdk}"
DLL=d2rl-map-target.dll
mkdir -p build ../../dist

if [ ! -d "$SDK/include" ]; then
	git init -q "$SDK"
	git -C "$SDK" fetch -q --depth 1 https://github.com/D2RLoader/PluginSDK.git "$SDK_COMMIT"
	git -C "$SDK" checkout -q FETCH_HEAD
fi

echo "== Simulated game tests"
g++ -std=c++20 -g -Wall -Wno-attributes -Wno-missing-field-initializers -fsanitize=address,undefined \
	"-D__cdecl=" "-D__fastcall=" "-D__declspec(x)=" -I "$SDK/include" tests/simulator.cpp -o build/simulator
./build/simulator

echo "== Windows DLL"
x86_64-w64-mingw32-windres -I "$SDK/include" src/map_target.rc -o build/map_target_rc.o
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -shared -static -s \
	-I "$SDK/include" src/map_target.cpp build/map_target_rc.o -o "build/$DLL"
cp "build/$DLL" ../../dist/
sha256sum "../../dist/$DLL"
