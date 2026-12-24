// Target Finder for Diablo II 1.14d. Loaded by Game.exe as version.dll (see version_proxy.cpp).
// It changes one pointer in memory, so that it runs once in each turn of the game's main loop,
// and one call, so that it draws once in each frame.
#include "arrow.h"
#include "backpack.h"
#include "christmas.h"
#include "cube.h"
#include "game.h"
#include "hats.h"
#include "hints.h"
#include "loot.h"
#include "map_icons.h"
#include "shortcuts.h"
#include "menu.h"
#include "potions.h"
#include "reveal.h"
#include "routes.h"
#include "stamina.h"
#include "status.h"
#include "targets.h"
#include "tree_lights.h"

#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

constexpr int   COLOR_GREEN = 2, COLOR_RED = 1, COLOR_BLUE = 3, COLOR_PURPLE = 11;
constexpr DWORD POTION_MESSAGE_INTERVAL = 2000;
constexpr DWORD HINT_INTERVAL           = 500;

struct Key {
	int  code;
	bool down = false;
};

d2::Api     g_game;
d2::DrawApi g_draw;
uintptr_t   g_base    = 0;
bool        g_greeted = false;
Key         g_revealKey { VK_F11 }, g_targetKey { VK_F9 }, g_markKey { VK_MBUTTON }, g_hintKey { VK_F10 }, g_menuKey { VK_F12 };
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
d2::ItemApi                      g_itemGame;
target_finder::PotionOrganizer     g_potions;
target_finder::BackpackSorter      g_sorter;
d2::TileApi                        g_tileGame;
target_finder::ChristmasTheme      g_christmas;
target_finder::ChristmasMonsters   g_monsters;
target_finder::TreeLights          g_treeLights;
bool                               g_hatDrawn = false;
d2::HintApi                        g_hintGame;
d2::StatusApi                      g_statusGame;
target_finder::MapPlaces           g_places;
d2::LootApi                        g_lootGame;
d2::SkillApi                       g_skillGame;
target_finder::QuickCast           g_quickCast;
Key                                g_portalKey { 'X' }, g_rejuvenationKey { 'F' };  // 0 is no key
int                                g_lastCode = 0;  // the key or mouse button of the last message
DWORD                              g_useTime  = 0;  // when a key used an item of the backpack
target_finder::LootSettings        g_loot;
target_finder::LootWatch           g_lootWatch;
DWORD                              g_lootTime  = 0;     // when the plugin looked for good items
int                                g_hideLabel = 0;     // 1 leaves out the label that the game writes now
target_finder::StatusSettings      g_status;
target_finder::StaminaSaver        g_stamina;
bool                               g_canSaveStamina = false, g_canEnlargeCube = false;  // the game is as the plugin expects there
bool                               g_cubeWanted = false;  // the setting
bool                               g_cubeOn     = false;  // the cube is large since the game started
std::wstring                       g_cubeNames;           // characters with items in the new places
target_finder::CubePanel           g_cubePanel;
target_finder::SaveSize            g_saveSize;
DWORD                              g_cubeTime = 0, g_saveWarningTime = 0;
std::vector<target_finder::Hint>   g_hints;
target_finder::Menu                g_menu;
WPARAM                             g_menuTook  = 0;  // the key that the menu used last, until it is up
bool                               g_hintsOn   = false;
DWORD                              g_hintsTime = 0;  // when they were read
DWORD                              g_potionMessage = 0;  // when the last message about a potion was printed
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

// Sends a call of the game to another function. The instruction holds the distance to its target.
auto PatchCall(uint32_t offset, void (*target)()) -> bool {
	return Patch(offset + 1, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target) - (g_base + offset + 5)));
}

auto IsUnchanged(const d2::Check& check) -> bool { return memcmp(reinterpret_cast<const void*>(g_base + check.offset), check.bytes, sizeof(check.bytes)) == 0; }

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
	g_places.Remember(level.number, g_targets);
	Log("area %u: %u targets, player at %d,%d", level.number, static_cast<unsigned>(g_targets.size()), position.x, position.y);
	for (const auto& target : g_targets) Log("  %ls (kind %d) at %d,%d", target.name, target.kind, target.x, target.y);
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
	Log("revealed area %u: %d rooms, %d objects, %d waypoint tiles", result.level, result.rooms, result.objects, result.waypointTiles);
	g_game.print(L"Map revealed.", COLOR_GREEN);
	auto* player = g_game.getPlayer();
	if (const auto* level = CurrentLevel(player); level && g_places.enabled) CollectOnce(player, *level);  // for the icons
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
	if (*g_draw.automapOn == 0 || *g_draw.automapScale <= 0) return;
	const auto point = target_finder::AutomapToWorld(g_draw, { *g_draw.mouseX, *g_draw.mouseY });
	target_finder::Target target { target_finder::Target::Mark, point.x, point.y, 0, L"Mark" };
	g_destination = 0;
	g_choosing    = false;
	CollectOnce(player, level);
	Follow(target);
}

auto IsHeld(int code) -> bool { return (GetAsyncKeyState(code) & 0x8000) != 0; }

// "Life 8/10  Mana 10/10  Rejuvenation 2/4", above the life of the character.
void DrawPotions() {
	constexpr struct {
		const wchar_t* name;
		int            color;
	} LABELS[] = { { L"Life", COLOR_RED }, { L"Mana", COLOR_BLUE }, { L"Rejuvenation", COLOR_PURPLE } };
	const int font = g_draw.setFont(target_finder::FONT);
	int       x    = target_finder::STATUS_X;
	const int y    = *g_draw.screenHeight - target_finder::STATUS_BOTTOM;
	for (int type = 0; type < target_finder::POTION_TYPES; ++type) {
		wchar_t text[40];
		swprintf(text, std::size(text), L"%ls %d/%d", LABELS[type].name, g_potions.Count(static_cast<target_finder::PotionType>(type)), g_potions.settings.wanted[type]);
		g_draw.text(text, x, y, LABELS[type].color, 0);
		x += g_draw.textWidth(text) + 14;
	}
	g_draw.setFont(font);
}

void OrganizePotions(d2::Unit* player, const d2::Level& level) {
	using Kind = target_finder::PotionAction;
	if (*g_game.mode > d2::LAST_OFFLINE_MODE) return;
	const bool mousePressed = IsHeld(VK_LBUTTON) || IsHeld(VK_RBUTTON);
	if (g_sorter.IsActive() && !g_potions.IsHolding(GetTickCount())) {
		using Result = target_finder::BackpackSorter::Result;
		const auto result = g_sorter.Update(g_itemGame, player, mousePressed, GetTickCount());
		if (result == Result::Busy) return;
		Log("backpack: %s", result == Result::Done ? "organized" : "stopped");
		if (result == Result::Done) g_game.print(L"Backpack organized.", COLOR_GREEN);
		else g_game.print(L"Could not finish organizing the backpack.", COLOR_RED);
	}
	const auto action       = g_potions.Update(g_itemGame, player, g_game.getUnitRoom(player), level.number, mousePressed, GetTickCount());
	static int monster = -1;  // the last one that was logged
	if (const int nearby = g_potions.MonsterNearby(); nearby >= 0 && nearby != monster) Log("replacement waits: monster %d is near", monster = nearby);
	if (action.kind == Kind::None) return;
	constexpr const char* NAMES[] = { "", "to the belt", "pick up", "hold", "place", "drop", "not moved" };
	Log("potion %.3s %u %s (life %d, mana %d, rejuvenation %d)", reinterpret_cast<const char*>(&action.code), action.id, NAMES[action.kind],
		g_potions.Count(target_finder::Life), g_potions.Count(target_finder::Mana), g_potions.Count(target_finder::Rejuvenation));
}

void SortBackpack(d2::Unit* player) {
	if (*g_game.mode > d2::LAST_OFFLINE_MODE) {
		g_game.print(L"Target Finder works only in single player.", COLOR_RED);
		return;
	}
	const int moves = g_sorter.Start(player->inventory, GetTickCount());
	Log("backpack: %d moves", moves);
	if (moves == 0) g_game.print(L"The backpack is already organized.", COLOR_GREEN);
}

// While an item is on the cursor for a moment, a click would drop it. This takes the clicks away.
void DropClicks() {
	if (!g_potions.IsHolding(GetTickCount()) && !g_sorter.IsHolding()) return;
	MSG message;
	for (const UINT click : { WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_RBUTTONDOWN, WM_RBUTTONDBLCLK })
		while (g_peekMessage(&message, nullptr, click, click, PM_REMOVE)) {}
}

// The game asks this just before it uses an item. The answer 1 stops the use and keeps the item.
auto __fastcall OnUseItem(d2::Unit* item, uint32_t forMercenary) -> int {
	if (forMercenary == 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE && g_potions.IsWasted(g_itemGame, g_game.getPlayer(), item)) {
		if (const auto now = GetTickCount(); now - g_potionMessage > POTION_MESSAGE_INTERVAL) {
			g_potionMessage = now;
			g_game.print(L"Potion kept: you do not need it now.", COLOR_GREEN);
		}
		return 1;
	}
	return g_itemGame.isBusy(item);
}

auto __fastcall OnUseFromBackpack(d2::Unit* item) -> int { return OnUseItem(item, 0); }

// The game keeps "for the mercenary" in ebx at this call.
__attribute__((naked)) void OnUseFromBelt() {
	asm("movl %%ebx, %%edx\n\tjmp %P0" : : "i"(OnUseItem));
}

// Game.exe calls this when it has just read the pixels of a tile.
void __stdcall OnTileLoaded(d2::Tile* tile) {
	g_tileGame.finishTile(tile);
	g_christmas.OnTileLoaded(g_tileGame, tile);
	g_treeLights.OnTileLoaded(tile);
}

// Draws a wall or tree, and then its lights in the same place. `draw` takes the tile and the light at each column.
template <typename Draw>
auto DrawLitTree(const d2::TilePlace* place, d2::Tile* tile, const uint32_t* light, Draw draw) -> int {
	const int drawn = draw(tile, light);
	if (!drawn || !g_christmas.enabled) return drawn;
	static bool logged = false;
	static constexpr uint32_t FULL_LIGHT[] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
	if (auto* lights = g_treeLights.LightsFor(tile, *place, GetTickCount())) {
		if (!logged) Log("first tree with lights: %d blocks at %d, %d", lights->blockCount, place->x, place->y);
		logged = true;
		draw(lights, FULL_LIGHT);
	}
	return drawn;
}

// Game.exe calls these to draw a wall or tree. The register esi holds its place.
auto __stdcall DrawWall(const d2::TilePlace* place, d2::Tile* tile, int x, int y, const uint32_t* light, int screenMode) -> int {
	const auto draw = reinterpret_cast<int(__stdcall*)(d2::Tile*, int, int, const uint32_t*, int)>(g_base + d2::WALL_DRAW_CALL_TARGET);
	return DrawLitTree(place, tile, light, [&](d2::Tile* used, const uint32_t* usedLight) { return draw(used, x, y, usedLight, screenMode); });
}
auto __stdcall DrawFadedWall(const d2::TilePlace* place, d2::Tile* tile, int x, int y, const uint32_t* light, int screenMode, int alpha) -> int {
	const auto draw = reinterpret_cast<int(__stdcall*)(d2::Tile*, int, int, const uint32_t*, int, int)>(g_base + d2::FADED_WALL_DRAW_CALL_TARGET);
	return DrawLitTree(place, tile, light, [&](d2::Tile* used, const uint32_t* usedLight) { return draw(used, x, y, usedLight, screenMode, alpha); });
}
__attribute__((naked)) void OnDrawWall() {
	asm("popl %%eax\n\tpushl %%esi\n\tpushl %%eax\n\tjmp %P0" : : "i"(DrawWall));
}
__attribute__((naked)) void OnDrawFadedWall() {
	asm("popl %%eax\n\tpushl %%esi\n\tpushl %%eax\n\tjmp %P0" : : "i"(DrawFadedWall));
}

// Dresses one part of a unit for Christmas while `draw` runs. It may change the colors.
template <typename Draw>
void DrawFestive(const d2::Unit* unit, d2::PictureRequest* request, const uint8_t* colors, Draw draw) {
	if (!g_christmas.enabled) return draw(colors);
	if (const auto* candy = g_monsters.ColorsFor(unit, *request)) return draw(candy);
	const auto getPicture = reinterpret_cast<int(__stdcall*)(d2::PictureRequest*, int, int)>(g_base + d2::GET_PICTURE);
	auto*      file       = g_monsters.PictureFor(unit, *request, colors, [&] { return getPicture(request, 0, 1) ? request->picture : nullptr; });
	if (!file) return draw(colors);
	if (!g_hatDrawn) {
		g_hatDrawn = true;
		Log("first hat: monster %u, picture of %d x %d", unit->row, file->picture->width, file->picture->height);
	}
	// With a file in the request, the game takes the picture from there.
	const auto frame = request->frame, direction = request->direction;
	request->file  = file;
	request->frame = request->direction = 0;
	draw(colors);
	request->file      = nullptr;
	request->frame     = frame;
	request->direction = direction;
}

// Game.exe calls these to draw one part of a unit, such as its head. The register esi holds the unit.
void __stdcall DrawPart(const d2::Unit* unit, d2::PictureRequest* request, int x, int y, uint32_t light, int mode, const uint8_t* colors) {
	const auto draw = reinterpret_cast<int(__stdcall*)(d2::PictureRequest*, int, int, uint32_t, int, const uint8_t*)>(g_base + d2::PART_DRAW_CALL_TARGET);
	DrawFestive(unit, request, colors, [&](const uint8_t* used) { draw(request, x, y, light, mode, used); });
}
void __stdcall DrawWorldPart(const d2::Unit* unit, d2::PictureRequest* request, int x, int y, uint32_t light, int mode, int screenMode, const uint8_t* colors) {
	const auto draw = reinterpret_cast<int(__stdcall*)(d2::PictureRequest*, int, int, uint32_t, int, int, const uint8_t*)>(g_base + d2::WORLD_PART_DRAW_CALL_TARGET);
	DrawFestive(unit, request, colors, [&](const uint8_t* used) { draw(request, x, y, light, mode, screenMode, used); });
}
__attribute__((naked)) void OnDrawPart() {
	asm("popl %%eax\n\tpushl %%esi\n\tpushl %%eax\n\tjmp %P0" : : "i"(DrawPart));
}
__attribute__((naked)) void OnDrawWorldPart() {
	asm("popl %%eax\n\tpushl %%esi\n\tpushl %%eax\n\tjmp %P0" : : "i"(DrawWorldPart));
}

auto IsLootFiltered() -> bool { return g_lastLevel != 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE; }

// Writes the name of an item on the ground in the style of the filter. The buffer of the game has room for 128 characters.
void WriteStyledName(const target_finder::Loot& loot, wchar_t* text) {
	constexpr size_t MOST = 127;
	const auto       name = target_finder::StyleName(g_loot, loot, text);
	if (name.size() <= MOST) wmemcpy(text, name.c_str(), name.size() + 1);
}

// Game.exe calls this for each item on the ground while the player holds Alt.
void __fastcall OnGroundName(d2::Unit* item, wchar_t* text, int size) {
	g_lootGame.writeName(item, text, size);
	g_hideLabel = 0;
	if (!item || !text || !IsLootFiltered()) return;
	const auto loot = target_finder::ReadLoot(g_itemGame, g_hintGame, g_lootGame, item);
	g_hideLabel     = target_finder::IsHidden(g_loot, loot);
	if (!g_hideLabel) WriteStyledName(loot, text);
}

// Then it looks for a free place for the label. Without one, it leaves the label out.
uintptr_t g_findLabelPlace = 0;
__attribute__((naked)) void OnGroundLabel() {
	asm("cmpl $0, %0\n\tjne 1f\n\tjmp *%1\n1:\txorl %%eax, %%eax\n\tret $0x14" : : "m"(g_hideLabel), "m"(g_findLabelPlace));
}

// Game.exe calls this for the item under the mouse. This one is never hidden.
void __fastcall OnHoveredName(d2::Unit* item, wchar_t* text, int size) {
	if (!item || text || !IsLootFiltered()) return g_lootGame.writeName(item, text, size);
	wchar_t name[256] {};
	g_lootGame.writeName(item, name, std::size(name));
	WriteStyledName(target_finder::ReadLoot(g_itemGame, g_hintGame, g_lootGame, item), name);
	g_lootGame.drawLabel(name, *g_lootGame.labelX, *g_lootGame.labelY, 0, 1);
}

void WatchLoot(d2::Unit* player, uint32_t level) {
	constexpr DWORD INTERVAL = 200;
	constexpr int   SOUND    = 14;  // the one of a finished quest
	const auto      now      = GetTickCount();
	auto*           room     = g_game.getUnitRoom(player);
	if (now - g_lootTime < INTERVAL || !room || !player->inventory || *g_game.mode > d2::LAST_OFFLINE_MODE) return;
	g_lootTime = now;
	bool sound = false;
	for (const auto& drop : g_lootWatch.Update(g_loot, g_itemGame, g_hintGame, g_lootGame, g_draw, player, room, level)) {
		constexpr struct {
			const wchar_t* text;
			int            color;
		} KINDS[] = { { L"", 0 }, { L"Unique item: ", target_finder::TEXT_GOLD }, { L"Set item: ", COLOR_GREEN }, { L"Rune: ", target_finder::TEXT_ORANGE } };
		const auto name = target_finder::ReadName(g_hintGame, drop.unit);
		Log("good item: %ls", name.c_str());
		if (!g_loot.notify) continue;
		g_game.print((KINDS[drop.good].text + name).c_str(), KINDS[drop.good].color);
		sound = true;
	}
	if (sound) g_lootGame.playSound(SOUND, nullptr, 0, 0, 0);
}

// Game.exe calls this to add the icon of a floor or wall tile to the automap.
void __fastcall OnTileIcon(d2::AutomapCell* cell, d2::AutomapCell** tree) { target_finder::AddTileCell(g_game, cell, tree); }

// Game.exe calls this in each frame, after the automap and before the panels.
// The icons go over the line to the target.
void DrawIcons() {
	auto icons = g_places.Icons(g_game, g_lastLevel);
	if (g_places.enabled && g_following && g_current.kind == target_finder::Target::Mark && g_targetLevel == g_lastLevel)
		icons.push_back({ target_finder::PLACE_ICONS[g_current.kind], target_finder::WorldToPixels(g_current.x, g_current.y), {} });
	if (g_loot.marks) {
		for (auto& icon : g_lootWatch.Icons(g_lastLevel)) icons.push_back(std::move(icon));
	}
	target_finder::DrawMapIcons(g_draw, icons);
}

void OnDraw() {
	if (g_christmas.enabled && g_lastLevel != 0) {
		const auto* row = g_game.getLevelRow(g_lastLevel);
		g_christmas.Draw(g_draw, row && row[d2::LEVEL_INSIDE_FIELD] == 0, GetTickCount());
	}
	if (g_lastLevel != 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE) {
		if (g_potions.settings.enabled && g_status.potions) DrawPotions();
		std::vector<std::wstring> lines;
		if (g_status.area) lines.push_back(target_finder::AreaText(g_game.getLevelRow(g_lastLevel), *g_hintGame.difficulty));
		if (auto* player = g_game.getPlayer(); player && g_status.experience) lines.push_back(target_finder::ExperienceText(g_statusGame, g_itemGame, player));
		target_finder::DrawStatus(g_draw, lines);
	}
	if (g_following) {
		auto*       player = g_game.getPlayer();
		const auto* level  = CurrentLevel(player);
		const bool  onRoute = g_destination != 0 && g_current.level != g_destination;
		if (level && level->number == g_lastLevel) {
			const auto here = target_finder::PixelsToWorld(g_draw.unitX(player), g_draw.unitY(player));
			target_finder::DrawTarget(g_draw, player, g_current, g_guide.From(g_map, here), onRoute ? g_routeNote : nullptr);
		}
	}
	if (g_lastLevel != 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE) DrawIcons();
	g_nextDrawing();
}

auto IsPanelOpen(int panel) -> bool { return g_itemGame.panels[panel] != 0; }

// Game.exe calls this in each frame, after the inventory.
void OnDrawPanels() {
	if (g_hintsOn && g_lastLevel != 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE && IsPanelOpen(d2::PANEL_INVENTORY)) {
		const bool leftIsFree = std::none_of(std::begin(d2::LEFT_PANELS), std::end(d2::LEFT_PANELS), IsPanelOpen);
		target_finder::DrawHints(g_draw, g_hintGame, g_hints, leftIsFree);
	}
	reinterpret_cast<void (*)()>(g_base + d2::PANEL_DRAW_CALL_TARGET)();
}

auto MousePoint() -> target_finder::Point { return { *g_draw.mouseX, *g_draw.mouseY }; }

// Game.exe calls this in each frame, after the panels and before the mouse pointer.
void OnDrawMenu() {
	reinterpret_cast<void (*)()>(g_base + d2::MENU_DRAW_CALL_TARGET)();
	if (g_lastLevel != 0) g_menu.Draw(g_draw, g_hintGame.box, MousePoint());
}

auto SettingsPath() -> std::wstring { return std::wstring(g_folder) + L"target-finder.ini"; }

void Save(const wchar_t* section, const wchar_t* name, const std::wstring& value) {
	if (!WritePrivateProfileStringW(section, name, value.c_str(), SettingsPath().c_str())) Log("could not save %ls in [%ls]: error %lu", name, section, GetLastError());
}
// The state of the cube has its own file. A new version of the mod can replace the other one, and a cube that gets small
// by accident could lose items.
auto CubePath() -> std::wstring { return std::wstring(g_folder) + L"target-finder-cube.ini"; }

auto SaveCube(const wchar_t* name, const std::wstring& value) -> bool {
	if (WritePrivateProfileStringW(L"cube", name, value.c_str(), CubePath().c_str())) return true;
	Log("could not save %ls of the cube: error %lu", name, GetLastError());
	return false;
}

void Save(const wchar_t* section, const wchar_t* name, int value) { Save(section, name, std::to_wstring(value)); }

void ToggleChristmas() {
	g_christmas.enabled = !g_christmas.enabled;
	g_christmas.UpdateTrees(g_tileGame);
	Save(L"christmas", L"enabled", g_christmas.enabled);
}

void ShowNumbers(bool shown) { *g_statusGame.lifeNumbers = *g_statusGame.manaNumbers = shown; }

void TogglePotions() {
	g_potions.settings.enabled = !g_potions.settings.enabled;
	Save(L"potions", L"enabled", g_potions.settings.enabled);
}

void ToggleHints() {
	g_hintsOn   = !g_hintsOn;
	g_hintsTime = 0;
	Save(L"hints", L"enabled", g_hintsOn);
}

void UpdateHints(d2::Unit* player, const d2::Level& level) {
	if (!g_hintsOn || *g_game.mode > d2::LAST_OFFLINE_MODE || !player->inventory || !IsPanelOpen(d2::PANEL_INVENTORY)) return;
	const auto now = GetTickCount();
	if (g_hintsTime != 0 && now - g_hintsTime < HINT_INTERVAL) return;
	const bool first = g_hintsTime == 0;
	g_hintsTime      = now | 1;
	g_hints          = target_finder::ReadHints(g_itemGame, g_hintGame, player, level.number);
	if (!first) return;
	Log("hints: %u", static_cast<unsigned>(g_hints.size()));
	for (const auto& hint : g_hints) Log("  %ls, %u items, %ls", target_finder::HINT_STYLES[hint.group].title, static_cast<unsigned>(hint.places.size()), hint.text.c_str());
}

auto IsPressed(Key& key, bool active) -> bool {
	const bool down    = active && IsHeld(key.code);
	const bool pressed = down && !key.down;
	key.down           = down;
	return pressed;
}

auto KeyName(const Key& key) -> std::wstring {
	if (key.code == 0) return L"Off";
	return key.code >= VK_F1 ? L"F" + std::to_wstring(key.code - VK_F1 + 1) : std::wstring(1, static_cast<wchar_t>(key.code));
}

// Game.exe jumps here when the player presses the key of a skill.
void __fastcall OnSkillKey(int slot) {
	const bool canCast = g_lastLevel != 0 && !g_menu.IsOpen() && !IsHeld(VK_RBUTTON);
	if (*g_game.mode > d2::LAST_OFFLINE_MODE) return g_skillGame.selectSkill(slot);
	g_quickCast.OnSkillKey(g_skillGame, g_draw, g_game.getPlayer(), slot, g_lastCode, target_finder::IsTown(g_lastLevel), canCast, GetTickCount());
}

void UseShortcuts(d2::Unit* player, uint32_t level, bool active) {
	constexpr DWORD PAUSE = 700;  // for the game to use the item
	g_quickCast.Update(g_skillGame, g_draw, player, [&](int code) { return active && IsHeld(code); }, GetTickCount());
	const bool listens = active && *g_skillGame.chatOn == 0 && *g_game.mode <= d2::LAST_OFFLINE_MODE;
	const bool portal  = g_portalKey.code != 0 && IsPressed(g_portalKey, listens);
	const bool drink   = g_rejuvenationKey.code != 0 && IsPressed(g_rejuvenationKey, listens);
	if ((!portal && !drink) || !player->inventory || g_itemGame.getStat(player, d2::STAT_LIFE, 0) <= 0) return;
	if (const auto& key = portal ? g_portalKey : g_rejuvenationKey; target_finder::IsGameKey(g_skillGame, key.code)) {
		g_game.print((KeyName(key) + L" has another use in the game. Choose another key in the menu.").c_str(), COLOR_RED);
		return;
	}
	if (GetTickCount() - g_useTime < PAUSE) return;
	if (portal && target_finder::IsTown(level)) {
		g_game.print(L"You are already in town.", COLOR_RED);
		return;
	}
	auto* item = portal ? target_finder::FindPortal(g_itemGame, player) : target_finder::FindRejuvenation(g_itemGame, player);
	if (!item) {
		g_game.print(portal ? L"No town portal in the backpack." : L"No rejuvenation potion in the backpack.", COLOR_RED);
		return;
	}
	if (!portal && g_potions.IsWasted(g_itemGame, player, item)) {
		g_game.print(L"Potion kept: you do not need it now.", COLOR_GREEN);
		return;
	}
	g_useTime = GetTickCount();
	target_finder::UseFromBackpack(g_itemGame, item, target_finder::PixelsToWorld(g_draw.unitX(player), g_draw.unitY(player)));
	Log("shortcut: %s", portal ? "portal" : "rejuvenation");
}

// The folder of the characters. The game knows it, also when another mod moved it.
auto SaveFolder() -> std::wstring {
	char folder[1024] {};
	reinterpret_cast<int(__fastcall*)(char*, int)>(g_base + d2::SAVE_FOLDER_FUNCTION)(folder, sizeof(folder));
	wchar_t wide[1024] {};
	MultiByteToWideChar(CP_ACP, 0, folder, -1, wide, std::size(wide));
	std::wstring path = wide;
	if (!path.empty() && path.back() != L'\\') path += L'\\';
	return path;
}

void ToggleCube() {
	if (!g_canEnlargeCube) return g_game.print(L"Another mod changes the cube, so it cannot be larger.", COLOR_RED);
	if (g_cubeWanted && !g_cubeNames.empty()) {
		g_game.print(L"First take all items out of the cube of:", COLOR_RED);
		return g_game.print(g_cubeNames.substr(0, 100).c_str(), COLOR_RED);
	}
	if (!g_cubeWanted) {
		SYSTEMTIME now;
		GetLocalTime(&now);
		wchar_t name[64];
		swprintf(name, std::size(name), L"backup-before-large-cube-%04d-%02d-%02d", now.wYear, now.wMonth, now.wDay);
		const auto folder = target_finder::BackUpCharacters(SaveFolder(), name);
		if (folder.empty()) {
			Log("cube: could not copy the characters");
			return g_game.print(L"Could not copy your characters, so the cube stays the same.", COLOR_RED);
		}
		Log("cube: the characters are also in %ls", folder.c_str());
		g_game.print(L"Your characters were copied to a new folder beside them.", COLOR_GREEN);
	}
	if (!SaveCube(L"large", g_cubeWanted ? L"0" : L"1")) return g_game.print(L"Could not save this setting, so the cube stays the same.", COLOR_RED);
	g_cubeWanted = !g_cubeWanted;
	g_game.print(g_cubeWanted == g_cubeOn ? L"The cube stays as it is." : L"Close Diablo and open it again to change the cube.", COLOR_GREEN);
}

// The game looks for a recipe with only the items in the gold squares first, and then with everything, like the original one.
// The game that runs behind the screen calls this, in its own turn.
target_finder::Ingredients g_ingredients;
bool                       g_onlyIngredients = false, g_recipeFound = false;
std::atomic<bool>          g_noRecipe        = false;  // the main loop tells the player
uintptr_t                  g_transmute = 0, g_makeRecipe = 0;

void __stdcall StartTransmute(const d2::Unit* player) {
	g_onlyIngredients = *g_game.mode <= d2::LAST_OFFLINE_MODE && g_ingredients.Read(player ? player->inventory : nullptr);
	g_recipeFound     = false;
}

auto __stdcall TryEverything() -> int { return std::exchange(g_onlyIngredients, false) && !g_recipeFound; }

void __stdcall EndTransmute() {
	if (!g_recipeFound) g_noRecipe = true;
}

auto __stdcall OnCubePage(d2::Unit* item) -> uint32_t {
	const uint8_t page = g_itemGame.getPage(item);
	return page == d2::CUBE_PAGE && g_onlyIngredients && !g_ingredients.Contains(item) ? d2::NO_PAGE : page;
}

void (__stdcall* g_startTransmute)(const d2::Unit*) = StartTransmute;
int (__stdcall* g_tryEverything)()                 = TryEverything;
void (__stdcall* g_endTransmute)()                  = EndTransmute;

// The player is in esi, and the function keeps esi, edi and ebx.
__attribute__((naked)) void OnTransmute() {
	asm("pushl %%esi\n\tcall *%0\n\tpushl 4(%%esp)\n\tcall *%3\n\tcall *%1\n\ttestl %%eax, %%eax\n\tjz 1f\n\tpushl 4(%%esp)\n\tcall *%3\n1:\tcall *%2\n\tret $4"
		: : "m"(g_startTransmute), "m"(g_tryEverything), "m"(g_endTransmute), "m"(g_transmute));
}

__attribute__((naked)) void OnRecipe() {
	asm("movb $1, %0\n\tjmp *%1" : : "m"(g_recipeFound), "m"(g_makeRecipe));
}

// Remembers who has items in the new places, and says when the file of the character is almost full.
void WatchCube(d2::Unit* player) {
	constexpr DWORD INTERVAL = 1000, WARNING_INTERVAL = 120000;
	const auto      now      = GetTickCount();
	if (g_noRecipe.exchange(false)) g_game.print(L"No recipe. Put only the ingredients in the gold squares of the cube.", COLOR_RED);
	if (!g_cubeOn || now - g_cubeTime < INTERVAL || !player->inventory || !player->name || *g_game.mode > d2::LAST_OFFLINE_MODE) return;
	g_cubeTime = now;
	const std::string  name(player->name, strnlen(player->name, 16));
	const std::wstring wideName(name.begin(), name.end());
	if (const auto names = target_finder::ChangeName(g_cubeNames, wideName, target_finder::UsesNewPlaces(player->inventory)); names != g_cubeNames) {
		g_cubeNames = names;
		SaveCube(L"characters", g_cubeNames);
	}
	WIN32_FILE_ATTRIBUTE_DATA file {};
	if (!GetFileAttributesExW((SaveFolder() + wideName + L".d2s").c_str(), GetFileExInfoStandard, &file)) return;  // not saved yet
	const auto time = static_cast<int64_t>(file.ftLastWriteTime.dwHighDateTime) << 32 | file.ftLastWriteTime.dwLowDateTime;
	const int  size = g_saveSize.Update(static_cast<int>(file.nFileSizeLow), time, target_finder::SaveSize::Measure(g_itemGame, g_hintGame, player->inventory));
	if (size < target_finder::SaveSize::WARNING || (g_saveWarningTime != 0 && now - g_saveWarningTime < WARNING_INTERVAL)) return;
	g_saveWarningTime = now;
	wchar_t text[120];
	swprintf(text, std::size(text), L"The file of this character is about %d%% full. When it is full, the game stops saving.", size * 100 / target_finder::SaveSize::MOST);
	g_game.print(text, COLOR_RED);
	g_game.print(L"Sell or drop some items.", COLOR_RED);
}

auto __stdcall OnStamina(d2::Unit* player, int stat, int change, int layer) -> int;
void __stdcall OnCubePanel(d2::PictureRequest* request, int x, int y, int color, int mode, const uint8_t* colors);

// The changes that can wait until somebody plays. Other mods made theirs by then, and found the original game.
void FinishChanges() {
	g_canSaveStamina = IsUnchanged(d2::STAMINA_CHECK) && PatchCall(d2::STAMINA_CALL, reinterpret_cast<void (*)()>(OnStamina));
	if (!g_canSaveStamina) Log("stamina: another mod changed the game there");
	if (g_cubeOn && !(IsUnchanged(d2::CUBE_PANEL_CHECK) && PatchCall(d2::CUBE_PANEL_CALL, reinterpret_cast<void (*)()>(OnCubePanel)))) Log("cube: another mod changed the panel");
	if (!g_cubeOn) return;
	if (!std::all_of(std::begin(d2::TRANSMUTE_CHECKS), std::end(d2::TRANSMUTE_CHECKS), IsUnchanged)) return Log("cube: another mod changed how it works, so it uses everything in it");
	g_transmute  = g_base + d2::TRANSMUTE_CALL_TARGET;
	g_makeRecipe = g_base + d2::RECIPE_CALL_TARGET;
	bool changed = PatchCall(d2::RECIPE_CALL, OnRecipe);
	for (const auto call : d2::CUBE_PAGE_CALLS) changed = changed && PatchCall(call, reinterpret_cast<void (*)()>(OnCubePage));
	if (!changed || !PatchCall(d2::TRANSMUTE_CALL, OnTransmute)) Log("cube: could not change how it works");
}

void OnMainLoop() {
	auto*       player = g_game.getPlayer();
	const auto* level  = CurrentLevel(player);
	if (!level) {
		ForgetTargets();
		g_sorter.Stop();
		g_hints.clear();
		if (!player) {  // the game ended; without a room, the player is only between two areas
			g_destination = 0;
			g_potions.Forget();
			g_lootWatch.Forget();
			g_places.Forget();
			g_quickCast.Forget(g_skillGame);
			g_saveSize.Forget();
			g_saveWarningTime = 0;
			g_menu.Close();
		}
		g_waiting   = false;
		g_lastLevel = 0;
		return;
	}
	if (g_christmas.enabled) g_monsters.Prepare(g_tileGame);
	if (g_lastLevel == 0 && g_status.numbers) ShowNumbers(true);
	if (!g_greeted) {
		g_greeted = true;
		FinishChanges();
		const bool perspective = *reinterpret_cast<uint32_t*>(g_base + d2::PERSPECTIVE) != 0 && *reinterpret_cast<uint32_t*>(g_base + d2::PERSPECTIVE + 4) != 0;
		Log("in game (mode %u, perspective %d)", *g_game.mode, perspective);
		wchar_t text[80];
		swprintf(text, std::size(text), L"Target Finder loaded. F%d opens the menu.", g_menuKey.code - VK_F1 + 1);
		g_game.print(text, COLOR_GREEN);
		if (g_christmas.enabled) g_game.print(L"Merry Christmas!", COLOR_RED);
		if (g_cubeOn && *g_game.mode > d2::LAST_OFFLINE_MODE) g_game.print(L"The larger cube is only for single player. Do not use it here.", COLOR_RED);
	}
	DWORD process = 0;
	GetWindowThreadProcessId(GetForegroundWindow(), &process);
	const bool active  = process == GetCurrentProcessId();
	const bool upper   = IsPressed(g_revealKey, active);
	const bool toggle  = upper && IsHeld(VK_CONTROL);
	const bool sort    = upper && !toggle && IsHeld(VK_SHIFT);
	const bool reveal  = upper && !toggle && !sort;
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
	if (toggle) {
		TogglePotions();
		g_game.print(g_potions.settings.enabled ? L"Potion and gold organizer on." : L"Potion and gold organizer off.", COLOR_GREEN);
	}
	if (sort) SortBackpack(player);
	OrganizePotions(player, *level);
	WatchLoot(player, level->number);
	if (IsPressed(g_menuKey, active)) {
		if (*g_game.mode <= d2::LAST_OFFLINE_MODE) g_menu.Toggle();
		else g_game.print(L"Target Finder works only in single player.", COLOR_RED);
	}
	if (IsPressed(g_hintKey, active)) {
		if (IsHeld(VK_CONTROL)) {
			ToggleChristmas();
			g_game.print(g_christmas.enabled ? L"Christmas theme on." : L"Christmas theme off.", COLOR_GREEN);
		} else {
			ToggleHints();
			g_game.print(!g_hintsOn ? L"Item hints off." : IsPanelOpen(d2::PANEL_INVENTORY) ? L"Item hints on." : L"Item hints on. Open the inventory.", COLOR_GREEN);
		}
	}
	UseShortcuts(player, level->number, active);
	WatchCube(player);
	UpdateHints(player, *level);
	if (reveal || entered) {
		g_waiting = true;
		g_waitEnd = GetTickCount() + 3000;
	}
	if (g_waiting) Reveal();
}

// Moves to the next key from F1 to F12 that has no other use here.
void ChangeKey(Key& key, const wchar_t* section, int direction) {
	const Key* keys[] = { &g_revealKey, &g_targetKey, &g_hintKey, &g_menuKey, &g_portalKey, &g_rejuvenationKey };
	do key.code = VK_F1 + (key.code - VK_F1 + direction + 12) % 12;
	while (std::any_of(std::begin(keys), std::end(keys), [&](const Key* other) { return other != &key && other->code == key.code; }));
	key.down = true;  // it must be up before it counts as pressed
	Save(section, L"key", KeyName(key));
}

constexpr const wchar_t* COLUMN_WORDS[] = { L"life", L"mana", L"rejuvenation", L"any" };  // as in the settings file

constexpr std::array<const wchar_t*, target_finder::HIDDEN_LOOT> HIDDEN_WORDS = { L"Nothing", L"Junk", L"+ Plain", L"+ Magic" };

// Moves to the next letter or F key without another use here or in the game. "Off" comes between F12 and A.
void ChangeShortcut(Key& key, const wchar_t* name, int direction) {
	std::vector<int> codes { 0 };
	for (int code = 'A'; code <= 'Z'; ++code) codes.push_back(code);
	for (int code = VK_F1; code <= VK_F12; ++code) codes.push_back(code);
	const Key* keys[] = { &g_revealKey, &g_targetKey, &g_hintKey, &g_menuKey, &g_portalKey, &g_rejuvenationKey };
	const auto isFree = [&](int code) {
		return code == 0
			|| (!target_finder::IsGameKey(g_skillGame, code) && std::none_of(std::begin(keys), std::end(keys), [&](const Key* other) { return other != &key && other->code == code; }));
	};
	const int count = static_cast<int>(codes.size());
	int       index = static_cast<int>(std::find(codes.begin(), codes.end(), key.code) - codes.begin()) % count;
	do index = (index + direction + count) % count;
	while (!isFree(codes[index]));
	key.code = codes[index];
	key.down = true;  // it must be up before it counts as pressed
	Save(L"shortcuts", name, KeyName(key));
}

void BuildMenu() {
	using target_finder::MenuRow;
	using Text     = std::wstring;
	using IsActive = std::function<bool()>;

	const auto toggle = [](const wchar_t* label, std::function<bool()> isOn, std::function<void()> change, IsActive isActive = {}) {
		return MenuRow { MenuRow::Switch, label, [change](int) { change(); }, isOn, {}, isActive };
	};
	// A switch that only changes and saves one setting.
	const auto option = [&](const wchar_t* label, bool& setting, const wchar_t* section, const wchar_t* name, IsActive isActive = {}) {
		return toggle(label, [&setting] { return setting; }, [&setting, section, name] { Save(section, name, setting = !setting); }, isActive);
	};
	const auto number = [](const wchar_t* label, int& setting, int most, int step, const wchar_t* unit, const wchar_t* section, const wchar_t* name, IsActive isActive) {
		const auto change = [&setting, most, step, section, name](int direction) { Save(section, name, setting = std::clamp((setting / step + direction) * step, 0, most)); };
		return MenuRow { MenuRow::Value, label, change, {}, [&setting, unit] { return std::to_wstring(setting) + unit; }, isActive };
	};
	const auto button = [](const wchar_t* label, std::function<void()> press) { return MenuRow { MenuRow::Button, label, [press](int) { press(); }, {}, {}, {} }; };
	const auto note   = [](const wchar_t* label) { return MenuRow { MenuRow::Note, label, {}, {}, {}, {} }; };
	const auto key    = [](const wchar_t* label, Key& key, const wchar_t* section) {
		return MenuRow { MenuRow::Value, label, [&key, section](int direction) { ChangeKey(key, section, direction); }, {}, [&key] { return KeyName(key); }, {} };
	};
	const auto shortcut = [](const wchar_t* label, Key& key, const wchar_t* name) {
		return MenuRow { MenuRow::Value, label, [&key, name](int direction) { ChangeShortcut(key, name, direction); }, {}, [&key] { return KeyName(key); }, {} };
	};
	const auto choice = [](const wchar_t* label, int& setting, const std::array<const wchar_t*, target_finder::HIDDEN_LOOT>& words, const wchar_t* section, const wchar_t* name) {
		const int  count  = static_cast<int>(words.size());
		const auto change = [&setting, count, section, name](int direction) { Save(section, name, setting = (setting + direction + count) % count); };
		return MenuRow { MenuRow::Value, label, change, {}, [&setting, &words]() -> Text { return words[setting]; }, {} };
	};
	auto&      potions     = g_potions.settings;
	const auto organizes   = [] { return g_potions.settings.enabled; };
	const auto isChristmas = [] { return g_christmas.enabled; };

	std::vector<MenuRow> potionRows {
		toggle(L"Organize potions and gold", organizes, TogglePotions),
		option(L"Pick up gold", potions.gold, L"gold", L"pick_up", organizes),
		option(L"Swap weak potions for stronger ones", potions.replace, L"potions", L"replace", organizes),
		number(L"Life potions to carry", potions.wanted[target_finder::Life], 40, 1, L"", L"potions", L"life", organizes),
		number(L"Mana potions to carry", potions.wanted[target_finder::Mana], 40, 1, L"", L"potions", L"mana", organizes),
		number(L"Rejuvenation potions to carry", potions.wanted[target_finder::Rejuvenation], 40, 1, L"", L"potions", L"rejuvenation", organizes),
		number(L"Do not use potions above", potions.fullPercent, 100, 5, L"%", L"potions", L"full", organizes),
	};
	for (int i = 0; i < d2::BELT_COLUMNS; ++i) {
		const auto change = [i](int direction) {
			auto&     columns = g_potions.settings.columns;
			const int last    = target_finder::POTION_TYPES;  // this one is "any"
			const int next    = ((columns[i] ? static_cast<int>(*columns[i]) : last) + direction + last + 1) % (last + 1);
			columns[i]        = next == last ? std::nullopt : std::optional(static_cast<target_finder::PotionType>(next));
			Text words;
			for (const auto& column : columns) words += (words.empty() ? L"" : L" ") + Text(COLUMN_WORDS[column ? static_cast<int>(*column) : last]);
			Save(L"potions", L"columns", words);
		};
		const auto value = [i]() -> Text {
			constexpr const wchar_t* NAMES[] = { L"Life", L"Mana", L"Rejuv.", L"Any" };
			const auto&              column  = g_potions.settings.columns[i];
			return NAMES[column ? static_cast<int>(*column) : target_finder::POTION_TYPES];
		};
		potionRows.push_back({ MenuRow::Value, L"Belt column " + std::to_wstring(i + 1), change, {}, value, organizes });
	}

	constexpr static std::array<const wchar_t*, target_finder::STAMINA_CHOICES> STAMINA_WORDS = { L"Like the game", L"2 times", L"3 times", L"5 times", L"No limit" };
	const auto changeStamina = [](int direction) {
		g_stamina.choice = (g_stamina.choice + direction + target_finder::STAMINA_CHOICES) % target_finder::STAMINA_CHOICES;
		Save(L"stamina", L"longer", target_finder::StaminaSaver::TIMES[g_stamina.choice]);
	};
	potionRows.push_back({ MenuRow::Value, L"Stamina lasts longer", changeStamina, {}, []() -> Text { return STAMINA_WORDS[g_stamina.choice]; }, [] { return g_canSaveStamina; } });

	g_menu.tabs = {
		{ L"Map", target_finder::ICON_TAB_MAP,
			{
				option(L"Reveal each area when you enter it", g_auto, L"reveal", L"automatic"),
				option(L"Icons of the places on the automap", g_places.enabled, L"target", L"icons"),
				option(L"Mark points with the middle button", g_marks, L"target", L"mark"),
				button(L"Reveal this area now", [] {
					g_waiting = true;
					g_waitEnd = GetTickCount() + 3000;
				}),
			} },
		{ L"Potions", target_finder::ICON_TAB_POTIONS, potionRows },
		{ L"Items", target_finder::ICON_TAB_ITEMS,
			{
				toggle(L"Show hints in the open inventory", [] { return g_hintsOn; }, ToggleHints),
				button(L"Organize the backpack now", [] {
					if (auto* player = g_game.getPlayer(); player && player->inventory) SortBackpack(player);
				}),
				toggle(L"Larger Horadric Cube", [] { return g_cubeWanted; }, ToggleCube),
				note(L"10 x 7 squares, after you open Diablo again"),
				note(L"It uses only what is in the gold squares"),
				note(L"Turn it off before you remove this mod"),
			} },
		{ L"Loot", target_finder::ICON_TAB_LOOT,
			{
				option(L"Colors of runes, gems and potions", g_loot.colors, L"loot", L"colors"),
				option(L"Sockets and ethereal in the name", g_loot.details, L"loot", L"details"),
				option(L"Item level in the name", g_loot.levels, L"loot", L"levels"),
				choice(L"Hide on the ground", g_loot.hidden, HIDDEN_WORDS, L"loot", L"hide"),
				number(L"Hide gold piles under", g_loot.gold, 5000, 50, L"", L"loot", L"gold", {}),
				option(L"Message and sound for good drops", g_loot.notify, L"loot", L"notify"),
				option(L"Good drops on the automap", g_loot.marks, L"loot", L"marks"),
				number(L"Good runes from number", g_loot.rune, 33, 1, L"", L"loot", L"rune", {}),
				note(L"Good drops: unique and set items, and these runes"),
			} },
		{ L"Interface", target_finder::ICON_TAB_INTERFACE,
			{
				toggle(L"Life and mana in numbers", [] { return g_status.numbers; }, [] {
					ShowNumbers(g_status.numbers = !g_status.numbers);
					Save(L"interface", L"numbers", g_status.numbers);
				}),
				option(L"Name and level of the area", g_status.area, L"interface", L"area"),
				option(L"Experience to the next level", g_status.experience, L"interface", L"experience"),
				option(L"Potions that you carry", g_status.potions, L"interface", L"potions", organizes),
			} },
		{ L"Christmas", target_finder::ICON_TAB_CHRISTMAS,
			{
				toggle(L"Christmas theme", isChristmas, ToggleChristmas),
				option(L"Falling snow", g_christmas.snowfall, L"christmas", L"snowfall", isChristmas),
				option(L"Lights and snow on the screen edges", g_christmas.screenEdges, L"christmas", L"screen_edges", isChristmas),
				toggle(L"Snow on trees and roofs", [] { return g_christmas.snowOnTrees; }, [] {
					g_christmas.snowOnTrees = !g_christmas.snowOnTrees;
					g_christmas.UpdateTrees(g_tileGame);
					Save(L"christmas", L"snow_on_trees", g_christmas.snowOnTrees);
				}, isChristmas),
				number(L"Trees with lights", g_treeLights.part, 100, 5, L"%", L"christmas", L"lights", isChristmas),
				number(L"Monsters and people with hats", g_monsters.part, 100, 5, L"%", L"christmas", L"hats", isChristmas),
			} },
		{ L"Keys", target_finder::ICON_TAB_KEYS,
			{
				option(L"Skill keys work like mouse buttons", g_quickCast.enabled, L"shortcuts", L"quick_cast"),
				shortcut(L"Open a town portal", g_portalKey, L"portal"),
				shortcut(L"Drink rejuvenation from the backpack", g_rejuvenationKey, L"rejuvenation"),
				key(L"This menu", g_menuKey, L"menu"),
				key(L"Reveal the area", g_revealKey, L"reveal"),
				note(L"with Ctrl: potions and gold on or off"),
				note(L"with Shift: organize the backpack"),
				key(L"Next target", g_targetKey, L"target"),
				note(L"with Ctrl: next important area"),
				note(L"with Shift: hide the arrow"),
				key(L"Item hints", g_hintKey, L"hints"),
				note(L"with Ctrl: Christmas theme on or off"),
			} },
	};
}

// The game changes the stamina of a running player here. Only the player runs like this, not the monsters.
auto __stdcall OnStamina(d2::Unit* player, int stat, int change, int layer) -> int {
	if (*g_game.mode <= d2::LAST_OFFLINE_MODE) change = g_stamina.Reduce(change);
	if (change == 0) return 0;
	return reinterpret_cast<int(__stdcall*)(d2::Unit*, int, int, int)>(g_base + d2::STAMINA_CALL_TARGET)(player, stat, change, layer);
}

void __fastcall OnInventoryTable(void* pool) {
	reinterpret_cast<void(__fastcall*)(void*)>(g_base + d2::INVENTORY_TABLE_CALL_TARGET)(pool);
	g_cubeOn = target_finder::EnlargeCube(*reinterpret_cast<d2::InventoryRow**>(g_base + d2::INVENTORY_ROWS), *reinterpret_cast<const int*>(g_base + d2::INVENTORY_ROW_COUNT));
	Log(g_cubeOn ? "cube: 10 x 7 squares" : "cube: another mod changed its size, so it stays the same");
}

// Draws the last part of the panel of the cube, and the new squares over the panel. The game draws the items later.
void __stdcall OnCubePanel(d2::PictureRequest* request, int x, int y, int color, int mode, const uint8_t* colors) {
	const auto draw = reinterpret_cast<void(__stdcall*)(d2::PictureRequest*, int, int, int, int, const uint8_t*)>(g_base + d2::CUBE_PANEL_CALL_TARGET);
	draw(request, x, y, color, mode, colors);
	if (!g_cubeOn) return;
	g_cubePanel.Paint(*reinterpret_cast<const d2::GridLayout*>(g_base + d2::CUBE_LAYOUT), [&](d2::PictureRequest& part, int left, int bottom) { draw(&part, left, bottom, color, mode, colors); });
}

// Gives the menu the messages that are for it. Returns true when the game must not see the message.
auto TakeForMenu(const MSG& message) -> bool {
	if (message.message == WM_KEYUP && message.wParam == g_menuTook) {
		g_menuTook = 0;
		return true;
	}
	if (!g_menu.IsOpen()) return false;
	switch (message.message) {
	case WM_KEYDOWN:
		if (!g_menu.Press(static_cast<int>(message.wParam))) return false;
		g_menuTook = message.wParam;
		return true;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		if (!g_menu.Contains(g_draw, MousePoint())) return false;
		g_menu.Click(g_draw, MousePoint());
		return true;
	case WM_RBUTTONDOWN:
	case WM_RBUTTONDBLCLK: return g_menu.Contains(g_draw, MousePoint());
	default: return false;
	}
}

// Game.exe calls this instead of PeekMessageA.
// The key or mouse button that the message says is down, or the one before.
auto CodeOf(const MSG& message, int before) -> int {
	switch (message.message) {
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN: return static_cast<int>(message.wParam);
	case WM_MBUTTONDOWN: return VK_MBUTTON;
	case WM_XBUTTONDOWN: return HIWORD(message.wParam) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
	default: return before;
	}
}

auto WINAPI OnPeekMessage(MSG* message, HWND window, UINT first, UINT last, UINT remove) -> BOOL {
	static bool busy = false;
	if (reinterpret_cast<uintptr_t>(__builtin_return_address(0)) == g_base + d2::MAIN_LOOP_RETURN && !busy) {
		busy = true;
		OnMainLoop();
		DropClicks();
		// The main loop only looks at the message here, and takes it later.
		MSG next;
		while (g_peekMessage(&next, window, first, last, PM_NOREMOVE)) {
			g_lastCode = CodeOf(next, g_lastCode);
			if (!TakeForMenu(next) || !g_peekMessage(&next, next.hwnd, next.message, next.message, PM_REMOVE)) break;
		}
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

// A letter, a key from F1 to F12, or Off.
auto ReadShortcut(const wchar_t* path, const wchar_t* name, int fallback) -> int {
	wchar_t key[16];
	GetPrivateProfileStringW(L"shortcuts", name, L"", key, 16, path);
	int number = 0;
	if (swscanf(key, L"F%d", &number) == 1 && number >= 1 && number <= 12) return VK_F1 + number - 1;
	if (_wcsicmp(key, L"off") == 0) return 0;
	const auto letter = towupper(key[0]);
	return key[0] != 0 && key[1] == 0 && letter >= 'A' && letter <= 'Z' ? letter : fallback;
}

void ReadSettings() {
	const auto  file = SettingsPath();
	const auto* path = file.c_str();
	g_revealKey.code = ReadKey(path, L"reveal", VK_F11);
	g_targetKey.code = ReadKey(path, L"target", VK_F9);
	g_hintKey.code   = ReadKey(path, L"hints", VK_F10);
	g_menuKey.code   = ReadKey(path, L"menu", VK_F12);
	g_portalKey.code       = ReadShortcut(path, L"portal", 'X');
	g_rejuvenationKey.code = ReadShortcut(path, L"rejuvenation", 'F');
	g_quickCast.enabled    = GetPrivateProfileIntW(L"shortcuts", L"quick_cast", 1, path) != 0;
	g_places.enabled = GetPrivateProfileIntW(L"target", L"icons", 1, path) != 0;
	g_marks          = GetPrivateProfileIntW(L"target", L"mark", 1, path) != 0;
	g_auto           = GetPrivateProfileIntW(L"reveal", L"automatic", 0, path) != 0;

	g_hintsOn        = GetPrivateProfileIntW(L"hints", L"enabled", 0, path) != 0;

	const auto loot = [&](const wchar_t* name, int fallback, int most) { return std::clamp(static_cast<int>(GetPrivateProfileIntW(L"loot", name, fallback, path)), 0, most); };
	g_loot.colors   = loot(L"colors", g_loot.colors, 1) != 0;
	g_loot.details  = loot(L"details", g_loot.details, 1) != 0;
	g_loot.levels   = loot(L"levels", g_loot.levels, 1) != 0;
	g_loot.hidden   = loot(L"hide", g_loot.hidden, target_finder::HIDDEN_LOOT - 1);
	g_loot.gold     = loot(L"gold", g_loot.gold, 5000);
	g_loot.notify   = loot(L"notify", g_loot.notify, 1) != 0;
	g_loot.marks    = loot(L"marks", g_loot.marks, 1) != 0;
	g_loot.rune     = loot(L"rune", g_loot.rune, 33);

	const int longer = GetPrivateProfileIntW(L"stamina", L"longer", target_finder::StaminaSaver::TIMES[g_stamina.choice], path);
	for (int i = 0; i < target_finder::STAMINA_CHOICES; ++i)
		if (target_finder::StaminaSaver::TIMES[i] == longer) g_stamina.choice = i;
	g_cubeWanted = GetPrivateProfileIntW(L"cube", L"large", 0, CubePath().c_str()) != 0;
	wchar_t names[1024];
	GetPrivateProfileStringW(L"cube", L"characters", L"", names, std::size(names), CubePath().c_str());
	g_cubeNames = names;

	const auto isShown  = [&](const wchar_t* name) { return GetPrivateProfileIntW(L"interface", name, 1, path) != 0; };
	g_status.numbers    = isShown(L"numbers");
	g_status.area       = isShown(L"area");
	g_status.experience = isShown(L"experience");
	g_status.potions    = isShown(L"potions");

	const auto isFestive    = [&](const wchar_t* name) { return GetPrivateProfileIntW(L"christmas", name, 1, path) != 0; };
	g_christmas.enabled     = isFestive(L"enabled");
	g_christmas.snowfall    = isFestive(L"snowfall");
	g_christmas.screenEdges = isFestive(L"screen_edges");
	g_christmas.snowOnTrees = isFestive(L"snow_on_trees");

	g_monsters.part     = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"christmas", L"hats", 50, path)), 0, 100);
	g_treeLights.part   = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"christmas", L"lights", 20, path)), 0, 100);

	auto&      potions = g_potions.settings;
	const auto read    = [&](const wchar_t* name, int fallback) { return static_cast<int>(GetPrivateProfileIntW(L"potions", name, fallback, path)); };
	potions.enabled                             = read(L"enabled", potions.enabled) != 0;
	potions.replace                             = read(L"replace", potions.replace) != 0;
	potions.wanted[target_finder::Life]         = read(L"life", potions.wanted[target_finder::Life]);
	potions.wanted[target_finder::Mana]         = read(L"mana", potions.wanted[target_finder::Mana]);
	potions.wanted[target_finder::Rejuvenation] = read(L"rejuvenation", potions.wanted[target_finder::Rejuvenation]);
	// One word for each column: life, mana, rejuvenation or any.
	wchar_t text[128], words[d2::BELT_COLUMNS][16] {};
	GetPrivateProfileStringW(L"potions", L"columns", L"", text, std::size(text), path);
	if (swscanf(text, L"%15ls %15ls %15ls %15ls", words[0], words[1], words[2], words[3]) == d2::BELT_COLUMNS) {
		for (int i = 0; i < d2::BELT_COLUMNS; ++i) {
			auto& column = potions.columns[i];
			column.reset();
			for (int type = 0; type < target_finder::POTION_TYPES; ++type)
				if (_wcsicmp(words[i], COLUMN_WORDS[type]) == 0) column = static_cast<target_finder::PotionType>(type);
		}
	}
	potions.gold                                = GetPrivateProfileIntW(L"gold", L"pick_up", 1, path) != 0;
	potions.fullPercent                         = read(L"full", potions.fullPercent);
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

// The game loads its tables before anybody can play, so this cannot wait like FinishChanges.
void ChangeCube() {
	g_canEnlargeCube = std::all_of(std::begin(d2::CUBE_CHECKS), std::end(d2::CUBE_CHECKS), IsUnchanged);
	if (!g_canEnlargeCube) Log("cube: another mod changed the game there");
	else if (g_cubeWanted) g_canEnlargeCube = PatchCall(d2::INVENTORY_TABLE_CALL, reinterpret_cast<void (*)()>(OnInventoryTable));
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
	BuildMenu();
	g_game = d2::LoadApi(g_base);
	AddVectoredExceptionHandler(0, LogCrash);
	g_draw        = d2::LoadDrawApi(g_base);
	g_nextDrawing = reinterpret_cast<void (*)()>(g_base + d2::DRAW_CALL_TARGET);
	g_peekMessage = *reinterpret_cast<decltype(&PeekMessageA)*>(g_base + d2::PEEK_MESSAGE_IMPORT);
	g_itemGame    = d2::LoadItemApi(g_base);
	g_hintGame    = d2::LoadHintApi(g_base);
	g_tileGame    = d2::LoadTileApi(g_base);
	g_statusGame  = d2::LoadStatusApi(g_base);
	g_lootGame    = d2::LoadLootApi(g_base);
	g_skillGame   = d2::LoadSkillApi(g_base);
	g_findLabelPlace = g_base + d2::GROUND_LABEL_CALL_TARGET;
	ChangeCube();
	for (const auto call : d2::WALL_DRAW_CALLS)
		if (!PatchCall(call, OnDrawWall)) return Log("off: could not change the game in memory");
	for (const auto call : d2::FADED_WALL_DRAW_CALLS)
		if (!PatchCall(call, OnDrawFadedWall)) return Log("off: could not change the game in memory");
	for (const auto jump : d2::SKILL_KEY_JUMPS)
		if (!PatchCall(jump, reinterpret_cast<void (*)()>(OnSkillKey))) return Log("off: could not change the game in memory");
	if (!PatchCall(d2::USE_FROM_BELT_CALL, OnUseFromBelt) || !PatchCall(d2::USE_FROM_BACKPACK_CALL, reinterpret_cast<void (*)()>(OnUseFromBackpack))
		|| !PatchCall(d2::TILE_LOADED_CALL, reinterpret_cast<void (*)()>(OnTileLoaded)) || !PatchCall(d2::TILE_ICON_CALL, reinterpret_cast<void (*)()>(OnTileIcon))
		|| !PatchCall(d2::PART_DRAW_CALL, OnDrawPart) || !PatchCall(d2::WORLD_PART_DRAW_CALLS[0], OnDrawWorldPart) || !PatchCall(d2::WORLD_PART_DRAW_CALLS[1], OnDrawWorldPart)
		|| !PatchCall(d2::PANEL_DRAW_CALL, OnDrawPanels) || !PatchCall(d2::MENU_DRAW_CALL, OnDrawMenu) || !PatchCall(d2::GROUND_NAME_CALL, reinterpret_cast<void (*)()>(OnGroundName))
		|| !PatchCall(d2::GROUND_LABEL_CALL, OnGroundLabel) || !PatchCall(d2::HOVERED_NAME_CALL, reinterpret_cast<void (*)()>(OnHoveredName)) || !PatchCall(d2::DRAW_CALL, OnDraw) || !Patch(d2::PEEK_MESSAGE_IMPORT, &OnPeekMessage)) {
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
