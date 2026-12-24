// Target Finder for Diablo II 1.14d. Loaded by Game.exe as version.dll (see version_proxy.cpp).
// It changes one pointer in memory, so that it runs once in each turn of the game's main loop,
// and one call, so that it draws once in each frame.
#include "arrow.h"
#include "game.h"
#include "reveal.h"
#include "routes.h"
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
Key         g_revealKey { VK_F11 }, g_targetKey { VK_F9 }, g_markKey { VK_MBUTTON };
bool        g_marks     = true;
bool        g_waiting   = false;  // the key was pressed, but the area is not ready
DWORD       g_waitEnd   = 0;
bool        g_auto      = false;
uint32_t    g_lastLevel = 0;

std::vector<target_finder::Target> g_targets;            // the targets of the area g_targetLevel
uint32_t                           g_targetLevel = 0;
size_t                             g_selected    = 0;      // in g_targets
bool                               g_choosing    = false;  // the arrow follows the one that the key selected
target_finder::Target              g_current {};           // where the arrow points
bool                               g_following   = false;
target_finder::WalkMap             g_map;                  // of the area g_targetLevel
target_finder::Guide               g_guide;                // to g_current
uint32_t                           g_destination = 0;      // the area at the end of the route, or 0
target_finder::Target              g_destinationName {};
wchar_t                            g_routeNote[80];
bool                               g_routeWaiting = false;  // the player entered an area that is not ready
DWORD                              g_routeStart   = 0;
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
	g_map.Clear();
	g_targetLevel = 0;
	g_following   = false;
	g_choosing    = false;
}

void Follow(const target_finder::Target& target) {
	g_current        = target;
	g_following      = true;
	const auto start = GetTickCount();
	g_guide.SetTarget(g_map, { target.x, target.y });
	Log("following %ls, way found in %lu ms", target.name, GetTickCount() - start);
}

void PrintWithName(const wchar_t* format, const wchar_t* name, int color) {
	wchar_t text[128];
	swprintf(text, 128, format, name);
	g_game.print(text, color);
}

void CollectOnce(d2::Unit* player, const d2::Level& level) {
	if (g_targetLevel == level.number) return;
	const auto position = target_finder::PixelsToWorld(g_draw.unitX(player), g_draw.unitY(player));
	g_targets           = target_finder::CollectTargets(g_game, level, position.x, position.y, g_map);
	g_targetLevel       = level.number;
	Log("area %u: %u targets, player at %d,%d", level.number, static_cast<unsigned>(g_targets.size()), position.x, position.y);
	for (const auto& target : g_targets) Log("  %ls (kind %d) at %d,%d", target.name, target.kind, target.x, target.y);
}

void SelectNextTarget(d2::Unit* player, const d2::Level& level) {
	g_destination = 0;
	CollectOnce(player, level);
	if (g_targets.empty()) {
		g_following = false;
		g_game.print(L"No targets in this area.", COLOR_RED);
		return;
	}
	g_selected = g_choosing ? (g_selected + 1) % g_targets.size() : 0;
	g_choosing = true;
	Follow(g_targets[g_selected]);
}

// Points at the exit to the destination or, in the last area, at the goal.
void ContinueRoute(d2::Unit* player, const d2::Level& level) {
	CollectOnce(player, level);
	g_choosing  = false;
	g_following = false;
	if (level.number == g_destination) {
		g_destination = 0;
		PrintWithName(L"You arrived: %ls.", g_destinationName.name, COLOR_GREEN);
		if (const auto* goal = target_finder::FindGoal(g_targets)) Follow(*goal);
		return;
	}
	if (const auto* exit = target_finder::FindExitTowards(g_targets, g_destination)) {
		const int areas = target_finder::DistancesTo(g_destination)[level.number];
		swprintf(g_routeNote, std::size(g_routeNote), L"to %ls, %d areas", g_destinationName.name, areas);
		Follow(*exit);
		return;
	}
	Log("no exit from area %u to area %u", level.number, g_destination);
	PrintWithName(L"No exit to %ls here.", g_destinationName.name, COLOR_RED);
}

void SelectNextDestination(d2::Unit* player, const d2::Level& level) {
	g_destination = target_finder::NextDestination(level.number, g_destination);
	if (g_destination == 0) {
		g_following = false;
		g_game.print(L"No destinations from this area.", COLOR_RED);
		return;
	}
	g_destinationName.level = g_destination;
	target_finder::SetLevelName(g_game, g_destinationName);
	ContinueRoute(player, level);
}

// Marks the point of the automap under the mouse.
void MarkPoint(d2::Unit* player, const d2::Level& level) {
	const HWND window = GetForegroundWindow();
	POINT      mouse;
	RECT       client;
	if (*g_draw.automapOn == 0 || *g_draw.automapScale <= 0) return;
	if (!GetCursorPos(&mouse) || !ScreenToClient(window, &mouse) || !GetClientRect(window, &client) || !PtInRect(&client, mouse)) return;
	const auto point = target_finder::AutomapToWorld(
		g_draw, { static_cast<int>(mouse.x * *g_draw.screenWidth / client.right), static_cast<int>(mouse.y * *g_draw.screenHeight / client.bottom) });
	target_finder::Target target { target_finder::Target::Mark, point.x, point.y, 0, L"Mark" };
	g_destination = 0;
	g_choosing    = false;
	CollectOnce(player, level);
	Follow(target);
}

// Game.exe calls this in each frame, after the automap and before the panels.
void OnDraw() {
	if (g_following) {
		auto*       player = g_game.getPlayer();
		const auto* level  = CurrentLevel(player);
		const bool  onRoute = g_destination != 0 && g_current.level != g_destination;
		if (level && level->number == g_lastLevel) {
			const auto here = target_finder::PixelsToWorld(g_draw.unitX(player), g_draw.unitY(player));
			target_finder::DrawTarget(g_draw, player, g_current, g_guide.From(g_map, here), onRoute ? g_routeNote : nullptr);
		}
	}
	g_nextDrawing();
}

auto IsHeld(int code) -> bool { return (GetAsyncKeyState(code) & 0x8000) != 0; }

auto IsPressed(Key& key, bool active) -> bool {
	const bool down    = active && IsHeld(key.code);
	const bool pressed = down && !key.down;
	key.down           = down;
	return pressed;
}

void OnMainLoop() {
	auto*       player = g_game.getPlayer();
	const auto* level  = CurrentLevel(player);
	if (!level) {
		ForgetTargets();
		if (!player) g_destination = 0;  // the game ended; without a room, the player is only between two areas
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
	const bool moved   = level->number != g_lastLevel;
	const bool entered = g_auto && moved && *g_game.mode <= d2::LAST_OFFLINE_MODE;
	g_lastLevel        = level->number;
	if (moved) {
		ForgetTargets();
		g_routeWaiting = g_destination != 0;
		g_routeStart   = GetTickCount();
	}
	const bool next = IsPressed(g_targetKey, active), mark = IsPressed(g_markKey, active && g_marks);
	if ((next || mark) && *g_game.mode > d2::LAST_OFFLINE_MODE) {
		g_game.print(L"Target Finder works only in single player.", COLOR_RED);
	} else if (next && IsHeld(VK_SHIFT)) {
		g_following = g_choosing = false;
		g_destination            = 0;
	} else if (next && IsHeld(VK_CONTROL)) {
		SelectNextDestination(player, *level);
	} else if (next) {
		SelectNextTarget(player, *level);
	} else if (mark) {
		MarkPoint(player, *level);
	}
	// The map can take long to change, but the route needs only the rooms.
	if (g_routeWaiting && (target_finder::IsAreaReady(g_game, *level) || GetTickCount() - g_routeStart > 2000)) {
		g_routeWaiting = false;
		if (g_destination != 0) ContinueRoute(player, *level);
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
	g_marks          = GetPrivateProfileIntW(L"target", L"mark", 1, path) != 0;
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
