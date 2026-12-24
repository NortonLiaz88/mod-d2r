// Target Finder for Diablo II 1.14d. Loaded by Game.exe as version.dll (see version_proxy.cpp).
// It changes one pointer in memory, so that it runs once in each turn of the game's main loop,
// and one call, so that it draws once in each frame.
#include "arrow.h"
#include "game.h"
#include "reveal.h"
#include "targets.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

constexpr int COLOR_GREEN = 2, COLOR_RED = 1;

struct Key {
	int  code;
	bool down = false;
};

d2::Api     g_game;
d2::DrawApi g_draw;
uintptr_t   g_base    = 0;
bool        g_greeted = false;
Key         g_revealKey { VK_F11 }, g_targetKey { VK_F9 };
bool        g_waiting   = false;  // the key was pressed, but the area is not ready
DWORD       g_waitEnd   = 0;
bool        g_auto      = false;
uint32_t    g_lastLevel = 0;

std::vector<target_finder::Target> g_targets;  // the targets of the area g_targetLevel
uint32_t                           g_targetLevel = 0;
size_t                             g_selected    = 0;
bool                               g_following   = false;
void (*g_nextDrawing)()                          = nullptr;  // the function that the game called at this point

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

auto CurrentLevel(d2::Unit* player) -> const d2::Level* {
	auto* room = player ? g_game.getUnitRoom(player) : nullptr;
	return room && room->room2 ? room->room2->level : nullptr;
}

void ForgetTargets() {
	g_targets.clear();
	g_targetLevel = 0;
	g_following   = false;
}

void SelectNextTarget(d2::Unit* player, const d2::Level& level) {
	if (*g_game.mode > d2::LAST_OFFLINE_MODE) {
		g_game.print(L"Target Finder works only in single player.", COLOR_RED);
		return;
	}
	if (g_targetLevel != level.number) {
		const auto position = target_finder::PixelsToWorld(g_draw.unitX(player), g_draw.unitY(player));
		g_targets           = target_finder::CollectTargets(g_game, level, position.x, position.y);
		g_targetLevel       = level.number;
		g_following         = false;
		Log("area %u: %u targets, player at %d,%d", level.number, static_cast<unsigned>(g_targets.size()), position.x, position.y);
		for (const auto& target : g_targets) Log("  %ls (kind %d) at %d,%d", target.name, target.kind, target.x, target.y);
	}
	if (g_targets.empty()) {
		g_game.print(L"No targets in this area.", COLOR_RED);
		return;
	}
	g_selected  = g_following ? (g_selected + 1) % g_targets.size() : 0;
	g_following = true;
}

// Game.exe calls this in each frame, after the automap and before the panels.
void OnDraw() {
	if (g_following) {
		auto*       player = g_game.getPlayer();
		const auto* level  = CurrentLevel(player);
		if (level && level->number == g_targetLevel) target_finder::DrawTarget(g_draw, player, g_targets[g_selected]);
	}
	g_nextDrawing();
}

auto IsPressed(Key& key, bool active) -> bool {
	const bool down    = active && (GetAsyncKeyState(key.code) & 0x8000) != 0;
	const bool pressed = down && !key.down;
	key.down           = down;
	return pressed;
}

void OnMainLoop() {
	auto*       player = g_game.getPlayer();
	const auto* level  = CurrentLevel(player);
	if (!level) {
		ForgetTargets();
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
	const bool active  = process == GetCurrentProcessId();
	const bool reveal  = IsPressed(g_revealKey, active);
	const bool entered = g_auto && level->number != g_lastLevel && *g_game.mode <= d2::LAST_OFFLINE_MODE;
	g_lastLevel        = level->number;
	if (level->number != g_targetLevel) ForgetTargets();
	if (IsPressed(g_targetKey, active)) {
		if (GetAsyncKeyState(VK_SHIFT) & 0x8000) g_following = false;
		else SelectNextTarget(player, *level);
	}
	if (reveal || entered) {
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

auto ReadKey(const wchar_t* path, const wchar_t* section, int fallback) -> int {
	wchar_t key[16];
	GetPrivateProfileStringW(section, L"key", L"", key, 16, path);
	int number = 0;
	return swscanf(key, L"F%d", &number) == 1 && number >= 1 && number <= 12 ? VK_F1 + number - 1 : fallback;
}

void ReadSettings() {
	wchar_t path[MAX_PATH + 32];
	swprintf(path, MAX_PATH + 32, L"%lstarget-finder.ini", g_folder);
	g_revealKey.code = ReadKey(path, L"reveal", VK_F11);
	g_targetKey.code = ReadKey(path, L"target", VK_F9);
	g_auto           = GetPrivateProfileIntW(L"reveal", L"automatic", 0, path) != 0;
}

template <typename T>
auto Patch(uint32_t offset, T value) -> bool {
	auto* place = reinterpret_cast<void*>(g_base + offset);
	DWORD old   = 0;
	if (!VirtualProtect(place, sizeof(value), PAGE_EXECUTE_READWRITE, &old)) return false;
	memcpy(place, &value, sizeof(value));
	VirtualProtect(place, sizeof(value), old, &old);
	FlushInstructionCache(GetCurrentProcess(), place, sizeof(value));
	return true;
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
	g_draw        = d2::LoadDrawApi(g_base);
	g_nextDrawing = reinterpret_cast<void (*)()>(g_base + d2::DRAW_CALL_TARGET);
	g_peekMessage = *reinterpret_cast<decltype(&PeekMessageA)*>(g_base + d2::PEEK_MESSAGE_IMPORT);
	const auto distance = reinterpret_cast<uintptr_t>(OnDraw) - (g_base + d2::DRAW_CALL + 5);  // a call holds the distance to its target
	if (!Patch(d2::DRAW_CALL + 1, static_cast<uint32_t>(distance)) || !Patch(d2::PEEK_MESSAGE_IMPORT, &OnPeekMessage)) {
		Log("off: could not change the game in memory");
		return;
	}
	Log("started, reveal key F%d, target key F%d, automatic %d", g_revealKey.code - VK_F1 + 1, g_targetKey.code - VK_F1 + 1, g_auto);
}

}

auto WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) -> BOOL {
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(self);
		Start(self);
	}
	return TRUE;
}
