// Runs the reveal code against a small fake game. Built as a 32-bit Windows program, like the real one.
#include "../src/reveal.h"

#include <cstdio>
#include <map>
#include <vector>

using namespace d2;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static Room1                  g_loaded[3];
static Room2                  g_rooms[3];
static Level                  g_level;
static AutomapLayer           g_layer;
static AutomapLayer*          g_layerPointer = &g_layer;
static LayerInfo              g_info;
static int                    g_actData;
static Act*                   g_act  = reinterpret_cast<Act*>(&g_actData);
static uint32_t               g_mode = 0;
static Unit*                  g_player;
static std::vector<Room1*>    g_revealed;
static std::vector<AutomapCell> g_cells;
static int                    g_added, g_removed;
static uint32_t               g_objectRows[OBJECT_COUNT][0x1C0 / 4];

static auto Find(int x, int y) -> int {
	for (int i = 0; i < 3; ++i)
		if (g_rooms[i].x == x && g_rooms[i].y == y) return i;
	return -1;
}

static auto __stdcall GetPlayer() -> Unit* { return g_player; }
static auto __stdcall GetUnitRoom(Unit*) -> Room1* { return &g_loaded[0]; }
static void __stdcall AddRoom(Act* act, uint32_t level, int x, int y, Room1*) {
	CHECK(act == g_act && level == 85);
	const int i      = Find(x, y);
	g_rooms[i].room1 = &g_loaded[i];
	++g_added;
}
static void __stdcall RemoveRoom(Act*, uint32_t, int x, int y, Room1*) {
	g_rooms[Find(x, y)].room1 = nullptr;
	++g_removed;
}
static void __stdcall RevealRoom(Room1* room, uint32_t evenIfUnseen, AutomapLayer* layer) {
	CHECK(evenIfUnseen == 1 && layer == &g_layer);
	g_revealed.push_back(room);
}
static auto __fastcall NewCell() -> AutomapCell* { return new AutomapCell {}; }
static void __fastcall AddCell(AutomapCell* cell, AutomapCell** tree) {
	if (tree == &g_layer.objects) g_cells.push_back(*cell);
	// Like the game: one icon for each place, in the order of y and x.
	while (*tree) {
		const int order = cell->y != (*tree)->y ? cell->y - (*tree)->y : cell->x - (*tree)->x;
		if (order == 0) return;
		tree = &(*tree)->children[order > 0];
	}
	*tree = cell;
}
static auto MakeCell(uint16_t icon, int16_t x, int16_t y) -> AutomapCell* { return new AutomapCell { 0, icon, x, y, 0, {} }; }
static auto __fastcall GetLayerInfo(uint32_t) -> LayerInfo* { return &g_info; }
static auto __stdcall GetObjectRow(uint32_t id) -> const uint8_t* { return reinterpret_cast<const uint8_t*>(g_objectRows[id]); }

int main() {
	Api game { GetPlayer, GetUnitRoom, AddRoom, RemoveRoom, RevealRoom, NewCell, AddCell, GetLayerInfo, GetObjectRow, nullptr, &g_act, &g_layerPointer, &g_mode, nullptr, nullptr, nullptr };
	PresetUnit randomObject { 0, 580, 1, nullptr, 0, 2, 1 };
	PresetUnit plain { 0, 5, 1, &randomObject, 0, 2, 1 };
	PresetUnit monster { 0, 6, 1, &plain, 0, 1, 1 };
	PresetUnit chest { 0, 6, 12, &monster, 0, 2, 7 };
	g_objectRows[6][OBJECT_AUTOMAP_FIELD / 4] = 376;
	g_level.number    = 85;
	g_level.firstRoom = &g_rooms[0];
	g_layer.number = g_info.layer = 7;
	for (int i = 0; i < 3; ++i) {
		g_rooms[i].x     = 100 + 8 * i;
		g_rooms[i].y     = 50;
		g_rooms[i].level = &g_level;
		g_rooms[i].next  = i < 2 ? &g_rooms[i + 1] : nullptr;
		g_loaded[i].room2 = &g_rooms[i];
	}
	g_rooms[0].loads   = 1;
	g_rooms[0].room1   = &g_loaded[0];  // the player is here
	g_rooms[2].presets = &chest;

	using target_finder::RevealCurrentLevel;
	using Status = target_finder::RevealResult;
	CHECK(RevealCurrentLevel(game).status == Status::NotReady);  // no player yet
	g_player = reinterpret_cast<Unit*>(&g_actData);
	for (uint32_t mode = 2; mode < 10; ++mode) {
		g_mode = mode;
		CHECK(RevealCurrentLevel(game).status == Status::Network);
	}
	g_mode         = 1;
	g_layer.number = 8;  // the map of another area
	CHECK(RevealCurrentLevel(game).status == Status::NotReady);
	g_layer.number = 7;
	CHECK(g_revealed.empty() && g_added == 0);

	const auto result = RevealCurrentLevel(game);
	CHECK(result.status == Status::Done && result.level == 85 && result.rooms == 3 && result.objects == 1);
	CHECK(g_revealed.size() == 3);
	CHECK(g_added == 2 && g_removed == 2);  // the room that was already loaded stays
	CHECK(g_rooms[0].room1 && !g_rooms[1].room1 && !g_rooms[2].room1);
	CHECK(g_cells.size() == 1 && g_cells[0].icon == 376);
	// Subtile (116 * 5 + 12, 50 * 5 + 7) = (592, 257)
	CHECK(g_cells[0].x == 537 && g_cells[0].y == 676);

	// A waypoint without its own icon gets one, unless its floor tile already gave it.
	PresetUnit waypoint { 0, 119, 20, nullptr, 0, 2, 10 };
	reinterpret_cast<uint8_t*>(g_objectRows[119])[OBJECT_ACTION_FIELD] = ACTION_WAYPOINT;
	g_rooms[2].presets = &waypoint;
	g_layer.objects    = nullptr;
	g_cells.clear();
	CHECK(RevealCurrentLevel(game).waypointTiles == 0);
	CHECK(g_cells.size() == 1 && g_cells[0].icon == 307);
	const auto place = g_cells[0];

	// The grass below the waypoint comes first, and the game would keep only the grass.
	using target_finder::AddTileCell;
	using target_finder::FindCell;
	for (const int dx : { 0, -8, 8, 16 }) AddTileCell(game, MakeCell(189, place.x + dx, place.y), &g_layer.floors);
	AddTileCell(game, MakeCell(307, place.x + 8, place.y), &g_layer.floors);
	CHECK(FindCell(g_layer.floors, place.x + 8, place.y)->icon == 307);
	CHECK(FindCell(g_layer.floors, place.x, place.y)->icon == 189 && FindCell(g_layer.floors, place.x + 16, place.y)->icon == 189);
	AddTileCell(game, MakeCell(19, place.x + 8, place.y), &g_layer.floors);  // more ground changes nothing
	CHECK(FindCell(g_layer.floors, place.x + 8, place.y)->icon == 307);
	AddTileCell(game, MakeCell(5, place.x, place.y + 4), &g_layer.floors);
	CHECK(FindCell(g_layer.floors, place.x, place.y + 4)->icon == 5);  // an empty place
	g_layer.objects = nullptr;
	g_cells.clear();
	const auto again = RevealCurrentLevel(game);
	CHECK(again.waypointTiles == 1 && again.objects == 0 && g_cells.empty());
	puts(g_failures ? "FAILED" : "reveal test passed");
	return g_failures != 0;
}
