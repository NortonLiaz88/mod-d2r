// Target Finder for Diablo II 1.14d. Loaded by Game.exe as version.dll (see version_proxy.cpp).
// It changes one pointer in memory, so that it runs once in each turn of the game's main loop.
#include "game.h"
#include "reveal.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

constexpr int COLOR_GREEN = 2, COLOR_RED = 1;

d2::Api   g_game;
uintptr_t g_base     = 0;
bool      g_greeted  = false;
bool      g_keyDown  = false;
bool      g_waiting  = false;  // the key was pressed, but the area is not ready
DWORD     g_waitEnd  = 0;
int       g_key      = VK_F11;
bool      g_auto     = false;
uint32_t  g_lastLevel = 0;
wchar_t   g_folder[MAX_PATH];
decltype(&PeekMessageA) g_peekMessage = nullptr;

void Log(const char* format, ...) {
	wchar_t path[MAX_PATH + 32];
	swprintf(path, MAX_PATH + 32, L"%lstarget-finder.log", g_folder);
	if (FILE* file = _wfopen(path, L"a")) {
		SYSTEMTIME now;
		GetLocalTime(&now);
		fprintf(file, "%02d:%02d:%02d ", now.wHour, now.wMinute, now.wSecond);
		va_list args;
		va_start(args, format);
		vfprintf(file, format, args);
		va_end(args);
		fputc('\n', file);
		fclose(file);
	}
}

auto CALLBACK LogCrash(EXCEPTION_POINTERS* info) -> LONG {
	static LONG count = 0;
	const auto  code  = info->ExceptionRecord->ExceptionCode;
	if ((code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_STACK_OVERFLOW) && InterlockedIncrement(&count) <= 5)
		Log("error 0x%08lX at 0x%p (Game.exe starts at 0x%p)", code, info->ExceptionRecord->ExceptionAddress, reinterpret_cast<void*>(g_base));
	return EXCEPTION_CONTINUE_SEARCH;
}

void Reveal() {
	const auto result = target_finder::RevealCurrentLevel(g_game);
	using Status      = target_finder::RevealResult;
	if (result.status == Status::NotReady) {
		if (static_cast<LONG>(GetTickCount() - g_waitEnd) < 0) return;  // try again in the next turn
		g_waiting = false;
		Log("the area was not ready");
		return;
	}
	g_waiting = false;
	if (result.status == Status::Network) {
		Log("off: this is a network game (mode %u)", *g_game.mode);
		g_game.print(L"Target Finder works only in single player.", COLOR_RED);
		return;
	}
	Log("revealed area %u: %d rooms, %d objects", result.level, result.rooms, result.objects);
	g_game.print(L"Map revealed.", COLOR_GREEN);
}

void OnMainLoop() {
	auto* player = g_game.getPlayer();
	auto* room   = player ? g_game.getUnitRoom(player) : nullptr;
	if (!room || !room->room2 || !room->room2->level) {
		g_waiting   = false;
		g_lastLevel = 0;
		return;
	}
	if (!g_greeted) {
		g_greeted = true;
		Log("in game (mode %u)", *g_game.mode);
		g_game.print(L"Target Finder loaded.", COLOR_GREEN);
	}
	DWORD process = 0;
	GetWindowThreadProcessId(GetForegroundWindow(), &process);
	const bool down    = process == GetCurrentProcessId() && (GetAsyncKeyState(g_key) & 0x8000) != 0;
	const bool pressed = down && !g_keyDown;
	g_keyDown          = down;
	const auto level   = room->room2->level->number;
	const bool entered = g_auto && level != g_lastLevel && *g_game.mode <= d2::LAST_OFFLINE_MODE;
	g_lastLevel        = level;
	if (pressed || entered) {
		g_waiting = true;
		g_waitEnd = GetTickCount() + 3000;
	}
	if (g_waiting) Reveal();
}

// Game.exe calls this instead of PeekMessageA.
auto WINAPI OnPeekMessage(MSG* message, HWND window, UINT first, UINT last, UINT remove) -> BOOL {
	static bool busy = false;
	if (reinterpret_cast<uintptr_t>(__builtin_return_address(0)) == g_base + d2::MAIN_LOOP_RETURN && !busy) {
		busy = true;
		OnMainLoop();
		busy = false;
	}
	return g_peekMessage(message, window, first, last, remove);
}

void ReadSettings() {
	wchar_t path[MAX_PATH + 32], key[16];
	swprintf(path, MAX_PATH + 32, L"%lstarget-finder.ini", g_folder);
	GetPrivateProfileStringW(L"reveal", L"key", L"F11", key, 16, path);
	int number = 0;
	if (swscanf(key, L"F%d", &number) == 1 && number >= 1 && number <= 12) g_key = VK_F1 + number - 1;
	g_auto = GetPrivateProfileIntW(L"reveal", L"automatic", 0, path) != 0;
}

auto IsSupportedGame(const uint8_t* base) -> bool {
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	const auto* nt  = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
	if (nt->FileHeader.TimeDateStamp != d2::IMAGE_TIMESTAMP) return false;
	for (const auto& check : d2::CHECKS) {
		if (memcmp(base + check.offset, check.bytes, sizeof(check.bytes)) != 0) {
			Log("off: Game.exe differs at 0x%06X", check.offset);
			return false;
		}
	}
	return true;
}

void Start(HMODULE self) {
	GetModuleFileNameW(self, g_folder, MAX_PATH);
	if (auto* slash = wcsrchr(g_folder, L'\\')) slash[1] = 0;
	wchar_t host[MAX_PATH];
	GetModuleFileNameW(nullptr, host, MAX_PATH);
	const auto* name = wcsrchr(host, L'\\');
	if (_wcsicmp(name ? name + 1 : host, L"Game.exe") != 0) return;  // other programs in the game folder

	const auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
	g_base           = reinterpret_cast<uintptr_t>(base);
	if (!IsSupportedGame(base)) {
		Log("off: this is not the Game.exe of version 1.14d");
		return;
	}
	ReadSettings();
	g_game = d2::LoadApi(g_base);
	AddVectoredExceptionHandler(0, LogCrash);
	auto* slot = reinterpret_cast<decltype(&PeekMessageA)*>(g_base + d2::PEEK_MESSAGE_IMPORT);
	DWORD old  = 0;
	if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
		Log("off: could not change the message function");
		return;
	}
	g_peekMessage = *slot;
	*slot         = OnPeekMessage;
	VirtualProtect(slot, sizeof(*slot), old, &old);
	Log("started, key F%d, automatic %d", g_key - VK_F1 + 1, g_auto);
}

}

auto WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) -> BOOL {
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(self);
		Start(self);
	}
	return TRUE;
}
