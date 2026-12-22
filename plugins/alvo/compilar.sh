#!/usr/bin/env bash
# Testa e compila o plugin no Linux ou no WSL.
# Requer: git, g++ e g++-mingw-w64-x86-64 (no Ubuntu: sudo apt install g++ g++-mingw-w64-x86-64)
set -euo pipefail
cd "$(dirname "$0")"
SDK_COMMIT=0b8f35a75278d2c83b499c06bb6641fd69c3e8b5
SDK="${D2RL_SDK:-build/sdk}"
mkdir -p build
if [ ! -d "$SDK/include" ]; then
	git init -q "$SDK"
	git -C "$SDK" fetch -q --depth 1 https://github.com/D2RLoader/PluginSDK.git "$SDK_COMMIT"
	git -C "$SDK" checkout -q FETCH_HEAD
fi

echo "== Testes no jogo simulado"
g++ -std=c++20 -g -Wall -Wno-attributes -Wno-missing-field-initializers -fsanitize=address,undefined \
	"-D__cdecl=" "-D__fastcall=" "-D__declspec(x)=" -include sstream -I "$SDK/include" testes/simulador.cpp -o build/simulador
./build/simulador

echo "== DLL para Windows"
x86_64-w64-mingw32-windres -I "$SDK/include" src/alvo.rc -o build/alvo_rc.o
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -shared -static -s \
	-I "$SDK/include" src/alvo.cpp build/alvo_rc.o -o build/d2rl-alvo-do-mapa.dll
sha256sum build/d2rl-alvo-do-mapa.dll
