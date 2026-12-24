// Runs the target list and the drawing against a small fake game. With a file name as argument, it also saves the drawing.
#include "../src/arrow.h"
#include "../src/routes.h"

#include <cstdio>
#include <string>
#include <utility>

using namespace d2;
using target_finder::Target;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

constexpr int ROOM_SIZE = 40;  // subtiles

// Rooms 0 and 1 belong to the area of the player. Room 2 is in the area below, and room 3 is a cave.
static uint16_t  g_flags[4][ROOM_SIZE * ROOM_SIZE];
static Collision g_collisions[4];
static Room1     g_loaded[4];
static Room2     g_rooms[4];
static Level     g_levels[3];
static int       g_actData;
static Act*      g_act = reinterpret_cast<Act*>(&g_actData);
static int       g_added, g_removed;
static uint8_t   g_objectRows[OBJECT_COUNT][0x1C0];
static uint8_t   g_levelRows[137][0x220];
static uint8_t   g_monsters[734 * MONSTER_SIZE], g_uniques[66 * SUPER_UNIQUE_SIZE];
static uint8_t   g_tableData[0xC60];
static const uint8_t* g_tables = g_tableData;

static auto Find(int x, int y) -> int {
	for (int i = 0; i < 4; ++i)
		if (g_rooms[i].x == x && g_rooms[i].y == y) return i;
	return -1;
}
static void __stdcall AddRoom(Act* act, uint32_t level, int x, int y, Room1*) {
	const int i = Find(x, y);
	CHECK(act == g_act && g_rooms[i].level->number == level);
	if (g_rooms[i].loads == 0) g_rooms[i].loads = 1;  // like the game, it counts only the first one
	g_rooms[i].room1 = &g_loaded[i];
	++g_added;
}
static void __stdcall RemoveRoom(Act*, uint32_t, int x, int y, Room1*) {
	auto& room = g_rooms[Find(x, y)];
	CHECK(room.loads > 0);
	if (room.loads > 0) --room.loads;
	++g_removed;
	// The game also frees the rooms around this one that nobody asked for.
	for (auto& other : g_rooms)
		if (other.loads == 0) other.room1 = nullptr;
}
static auto __stdcall GetObjectRow(uint32_t id) -> const uint8_t* { return g_objectRows[id]; }
static auto __stdcall GetLevelRow(uint32_t level) -> const uint8_t* { return g_levelRows[level]; }
static auto __fastcall GetString(uint16_t index) -> const wchar_t* { return index == 3021 ? L"Andariel" : index == 2872 ? L"Rakanishu" : L"?"; }

template <typename T>
static void Put(uint8_t* row, size_t offset, T value) {
	memcpy(row + offset, &value, sizeof(value));
}

static int                  g_width = 800, g_height = 600;
static std::vector<uint8_t> g_image(800 * 600);
static int                  g_font = 1, g_lines = 0;
static std::wstring         g_label;
static POINT                g_labelPosition;
static POINT                g_player;

static void __fastcall DrawLabel(const wchar_t* text, int x, int y, int, int center) {
	CHECK(g_font == 6 && center == 0);
	g_label         = text;
	g_labelPosition = { x, y };
}
static auto __fastcall SetFont(int font) -> int { return std::exchange(g_font, font); }
static auto __fastcall TextWidth(const wchar_t* text) -> int { return 7 * static_cast<int>(wcslen(text)); }
static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int alpha) {
	CHECK(alpha == 0xFF && x1 >= 0 && x1 < g_width && x2 >= 0 && x2 < g_width && y1 >= 0 && y1 < g_height && y2 >= 0 && y2 < g_height);
	const int steps = std::max({ std::abs(x2 - x1), std::abs(y2 - y1), 1 });
	for (int i = 0; i <= steps; ++i) g_image[(y1 + (y2 - y1) * i / steps) * g_width + x1 + (x2 - x1) * i / steps] = static_cast<uint8_t>(color);
	++g_lines;
}
static auto __stdcall UnitX(Unit*) -> int { return g_player.x; }
static auto __stdcall UnitY(Unit*) -> int { return g_player.y; }
static auto __stdcall CameraX() -> int { return g_player.x - g_width / 2; }
static auto __stdcall CameraY() -> int { return g_player.y - g_height / 2 + 8; }

static void SetPlayer(int x, int y) {
	const auto pixels = target_finder::WorldToPixels(x, y);
	g_player          = { pixels.x, pixels.y };
	g_label.clear();
	g_lines = 0;
}

static void TestTargets(const Api& game) {
	target_finder::WalkMap map;
	const auto targets = target_finder::CollectTargets(game, g_levels[0], 500, 250, map);
	CHECK(g_added == g_removed && g_added > 0);
	CHECK(g_rooms[0].loads == 0 && g_rooms[1].loads == 1);  // as they were
	CHECK(g_rooms[1].room1 && !g_rooms[2].room1 && !g_rooms[3].room1);
	CHECK(targets.size() == 7);
	if (targets.size() != 7) return;
	const auto is = [&](int i, Target::Kind kind, const wchar_t* name, int x, int y) {
		const auto& target = targets[i];
		const bool  same   = target.kind == kind && wcscmp(target.name, name) == 0 && target.x == x && target.y == y;
		if (!same) printf("target %d is %ls (kind %d) at %d,%d\n", i, target.name, target.kind, target.x, target.y);
		return same;
	};
	CHECK(is(0, Target::Quest, L"Cairn Stones", 510, 260));
	CHECK(is(1, Target::Exit, L"Cold Plains", 519, 289));  // the middle of the 10 open subtiles, 515 to 524
	CHECK(is(2, Target::Exit, L"Cave Level 1", 550, 255)); // one of the two presets of the same door
	CHECK(is(3, Target::Waypoint, L"Waypoint", 545, 270));
	CHECK(is(4, Target::Boss, L"Rakanishu", 503, 254));
	CHECK(is(5, Target::Boss, L"Andariel", 560, 280));
	CHECK(is(6, Target::Chest, L"Special Chest", 505, 255));
	CHECK(map.IsOpen({ 500, 250 }) && map.IsOpen({ 579, 289 }) && !map.IsOpen({ 500, 289 }) && !map.IsOpen({ 499, 250 }) && !map.IsOpen({ 500, 290 }));
	CHECK(targets[1].level == 3 && targets[2].level == 9);
}

static void TestDrawing(const char* file) {
	int            automapOn = 1, scale = 10, automapX = 0, automapY = 0;
	RECT           area = { -16, -16, 800, 600 };
	const DrawApi  draw { DrawLabel, SetFont, TextWidth, DrawLine, UnitX, UnitY, CameraX, CameraY, &g_width, &g_height,
        &automapOn, &scale, &automapX, &automapY, &area, nullptr, nullptr };
	const Target   target { Target::Exit, 700, 300, 3, L"Cold Plains" };
	for (int y = 200; y <= 400; y += 7) {
		for (int x = 600; x <= 800; x += 7) {  // from every side, near and far
			SetPlayer(x, y);
			automapX = g_player.x / 10 - 400;
			automapY = g_player.y / 10 - 300;
			target_finder::DrawTarget(draw, nullptr, target, {});
			CHECK(g_font == 1 && g_lines > 40);
			CHECK(g_label.starts_with(L"Cold Plains  ") && g_label.ends_with(L" m"));
			CHECK(g_labelPosition.x >= 0 && g_labelPosition.y > 0 && g_labelPosition.y < 552);
		}
	}
	const auto center = [&] { return g_labelPosition.x + TextWidth(g_label.c_str()) / 2; };
	SetPlayer(600, 300);  // the target is to the right and down
	target_finder::DrawTarget(draw, nullptr, target, {});
	CHECK(g_label == L"Cold Plains  61 m" && center() > 400 && g_labelPosition.y > 300);
	SetPlayer(700, 400);  // up and to the right
	target_finder::DrawTarget(draw, nullptr, target, {});
	CHECK(center() > 400 && g_labelPosition.y < 300);
	SetPlayer(700, 300);
	target_finder::DrawTarget(draw, nullptr, target, {});
	CHECK(g_label == L"Cold Plains  0 m" && std::abs(center() - 400) < 8);
	target_finder::DrawTarget(draw, nullptr, target, {}, L"to Den of Evil, 2 areas");
	CHECK(g_label == L"to Den of Evil, 2 areas");
	const auto marked = target_finder::AutomapToWorld(draw, { 500, 340 });
	const auto pixels = target_finder::WorldToPixels(marked.x, marked.y);
	CHECK(std::abs(pixels.x / scale - automapX + 8 - 500) <= 3 && std::abs(pixels.y / scale - automapY - 8 - 340) <= 3);
	SetPlayer(700, 300);
	target_finder::DrawTarget(draw, nullptr, target, {});
	const int withMap = g_lines;
	automapOn         = 0;
	SetPlayer(700, 300);
	target_finder::DrawTarget(draw, nullptr, target, {});
	CHECK(g_lines < withMap);
	if (!file) return;
	automapOn = 1;
	std::fill(g_image.begin(), g_image.end(), 0);
	for (const auto [x, y] : { POINT { 600, 300 }, POINT { 700, 400 }, POINT { 698, 306 } }) {
		SetPlayer(x, y);
		automapX = g_player.x / 10 - 400;
		automapY = g_player.y / 10 - 300;
		target_finder::DrawTarget(draw, nullptr, target, {});
	}
	if (FILE* out = fopen(file, "wb")) {
		fwrite(g_image.data(), 1, g_image.size(), out);
		fclose(out);
	}
}

// An area of 200 x 200 subtiles in four rooms, with a wall at x = 100 that has one gap at y = 180 to 185.
static void TestWalking(const char* file) {
	using namespace target_finder;
	static uint16_t flags[4][100 * 100];
	WalkMap         map;
	for (int i = 0; i < 4; ++i) {
		const int left = i % 2 * 100, top = i / 2 * 100;
		for (int y = 0; y < 100; ++y)
			for (int x = 0; x < 100; ++x) flags[i][y * 100 + x] = left + x >= 100 && left + x < 104 && (top + y < 180 || top + y > 185) ? 5 : 0;
		map.Add({ 1000 + left, 2000 + top, 100, 100, {}, flags[i] });
	}
	map.Finish();
	Guide guide;
	guide.SetTarget(map, { 1150, 2050 });
	const auto path = guide.From(map, { 1050, 2050 });
	CHECK(path.corners.size() >= 4 && path.corners.front().x == 1050 && path.corners.back().x == 1150);
	for (size_t i = 1; i < path.corners.size(); ++i) CHECK(map.IsStraight(path.corners[i - 1], path.corners[i]));
	const double shortest = 2 * DistanceInMeters({ 1050, 2050 }, { 1102, 2180 });
	CHECK(path.meters >= shortest - 3 && path.meters < shortest * 1.12);
	CHECK(guide.From(map, { 1050, 2100 }).meters < path.meters - 20);  // it changes when the player walks
	const auto open = guide.From(map, { 1190, 2020 });
	CHECK(open.corners.size() <= 3 && std::abs(open.meters - DistanceInMeters({ 1190, 2020 }, { 1150, 2050 })) < 2);
	CHECK(guide.From(map, { 500, 500 }).corners.empty());
	guide.SetTarget(map, { 1102, 2050 });  // inside the wall
	CHECK(!guide.From(map, { 1050, 2050 }).corners.empty());
	guide.SetTarget(map, { 3000, 3000 });
	CHECK(guide.From(map, { 1050, 2050 }).corners.empty());

	// The arrow follows the way: down the wall, not through it.
	int           automapOn = 1, scale = 10;
	RECT          area = { -16, -16, 800, 600 };
	SetPlayer(1050, 2050);
	int           automapX = g_player.x / 10 - 400, automapY = g_player.y / 10 - 300;
	const DrawApi draw { DrawLabel, SetFont, TextWidth, DrawLine, UnitX, UnitY, CameraX, CameraY, &g_width, &g_height,
		&automapOn, &scale, &automapX, &automapY, &area, nullptr, nullptr };
	std::fill(g_image.begin(), g_image.end(), 0);
	const Target target { Target::Exit, 1150, 2050, 3, L"Cold Plains" };
	DrawTarget(draw, nullptr, target, path);
	CHECK(g_labelPosition.x + TextWidth(g_label.c_str()) / 2 < 400 && g_labelPosition.y > 300);
	if (FILE* out = file ? fopen(file, "wb") : nullptr) {
		fwrite(g_image.data(), 1, g_image.size(), out);
		fclose(out);
	}

	// The largest areas must not stop the game for long.
	std::vector<uint16_t> large(1000 * 1000, 0);
	map.Clear();
	map.Add({ 0, 0, 1000, 1000, {}, large.data() });
	map.Finish();
	const auto start = GetTickCount();
	guide.SetTarget(map, { 990, 990 });
	const auto middle = GetTickCount();
	for (int i = 0; i < 20; ++i) guide.From(map, { i, 5 });
	printf("large area: %lu ms for a target, %lu ms for 20 steps\n", middle - start, GetTickCount() - middle);
}

static void TestRoutes() {
	using namespace target_finder;
	const auto toEye = DistancesTo(85);
	CHECK(toEye[85] == 0 && toEye[76] == 1 && toEye[75] == 2 && toEye[83] == 7 && toEye[1] == UNREACHABLE);
	// Every destination can be reached from the town, except the way through a portal that opens only in the game.
	const uint32_t towns[] = { 1, 40, 75, 103, 109 };
	int            reached = 0;
	for (const auto town : towns) {
		uint32_t destination = 0;
		for (int i = 0; i < 20; ++i) {
			const auto next = NextDestination(town, destination);
			CHECK(next != 0 && next != town);
			if (i > 0 && next == NextDestination(town, 0)) break;
			destination = next;
			++reached;
		}
	}
	CHECK(reached == static_cast<int>(std::size(DESTINATIONS)) - 1);
	CHECK(NextDestination(121, 0) == 124 && NextDestination(38, 0) == 0);

	const std::vector<Target> targets { { Target::Quest, 0, 0, 0, L"quest" }, { Target::Exit, 0, 0, 76, L"Spider Forest" },
		{ Target::Exit, 0, 0, 78, L"Flayer Jungle" }, { Target::Boss, 0, 0, 0, L"boss" } };
	CHECK(FindExitTowards(targets, 85) == &targets[1]);
	CHECK(FindExitTowards(targets, 102) == &targets[2]);
	CHECK(FindExitTowards(targets, 37) == nullptr);
	CHECK(FindGoal(targets) == &targets[0] && FindGoal({}) == nullptr);
}

int main(int count, char** arguments) {
	const uint32_t numbers[] = { 4, 3, 9 };
	const wchar_t* names[]   = { L"Stony Field", L"Cold Plains", L"Cave Level 1" };
	for (int i = 0; i < 3; ++i) {
		g_levels[i].number = numbers[i];
		memcpy(g_levelRows[numbers[i]] + LEVEL_NAME_FIELD, names[i], (wcslen(names[i]) + 1) * sizeof(wchar_t));
	}
	const int places[4][3] = { { 100, 50, 0 }, { 108, 50, 0 }, { 100, 58, 1 }, { 400, 400, 2 } };
	for (int i = 0; i < 4; ++i) {
		g_rooms[i].x = places[i][0];
		g_rooms[i].y = places[i][1];
		g_rooms[i].level      = &g_levels[places[i][2]];
		g_collisions[i]       = { g_rooms[i].x * 5, g_rooms[i].y * 5, ROOM_SIZE, ROOM_SIZE, {}, g_flags[i] };
		g_loaded[i].room2     = &g_rooms[i];
		g_loaded[i].collision = &g_collisions[i];
	}
	g_levels[0].firstRoom = &g_rooms[0];
	g_rooms[0].next       = &g_rooms[1];
	g_rooms[0].room1      = &g_loaded[0];  // still loaded, but nobody holds it
	g_rooms[1].room1      = &g_loaded[1];  // the player is here
	g_rooms[1].loads      = 1;
	Room2* near0[]        = { &g_rooms[1], &g_rooms[2] };
	g_rooms[0].neighbors     = near0;
	g_rooms[0].neighborCount = 2;
	// The last row of room 0 is open at 503 to 507 and at 515 to 524.
	for (int x = 0; x < ROOM_SIZE; ++x) g_flags[0][(ROOM_SIZE - 1) * ROOM_SIZE + x] = (x >= 3 && x <= 7) || (x >= 15 && x <= 24) ? 0 : 5;

	const uint32_t warp = 7, otherWarp = 8;
	RoomTile       back { &g_rooms[0], nullptr, {}, &otherWarp }, cave { &g_rooms[3], &back, {}, &warp };
	g_rooms[1].exits = &cave;
	PresetUnit presets0[] = { { 0, 17, 10, nullptr, 0, 2, 10 }, { 0, 737, 3, nullptr, 0, 1, 4 }, { 0, 397, 5, nullptr, 0, 2, 5 },
		{ 0, 580, 1, nullptr, 0, 2, 1 }, { 0, 5, 1, nullptr, 0, 2, 1 }, { 0, 900, 1, nullptr, 0, 1, 1 }, { 0, 20, 1, nullptr, 0, 1, 1 } };
	PresetUnit presets1[] = { { 0, 7, 10, nullptr, 0, 5, 5 }, { 0, 7, 14, nullptr, 0, 5, 5 }, { 0, 8, 1, nullptr, 0, 5, 1 },
		{ 0, 119, 5, nullptr, 0, 2, 20 }, { 0, 156, 20, nullptr, 0, 1, 30 } };
	for (size_t i = 1; i < std::size(presets0); ++i) presets0[i - 1].next = &presets0[i];
	for (size_t i = 1; i < std::size(presets1); ++i) presets1[i - 1].next = &presets1[i];
	g_rooms[0].presets = presets0;
	g_rooms[1].presets = presets1;

	g_objectRows[119][OBJECT_ACTION_FIELD] = ACTION_WAYPOINT;
	Put<const uint8_t*>(g_tableData, MONSTERS, g_monsters);
	Put<uint32_t>(g_tableData, MONSTER_COUNT, 734);
	Put<const uint8_t*>(g_tableData, SUPER_UNIQUES, g_uniques);
	Put<uint32_t>(g_tableData, SUPER_UNIQUE_COUNT, 66);
	Put<uint16_t>(g_monsters + 156 * MONSTER_SIZE, MONSTER_TITLE, 3021);
	Put<uint16_t>(g_uniques + 3 * SUPER_UNIQUE_SIZE, SUPER_UNIQUE_TITLE, 2872);

	Api game {};
	game.addRoom      = AddRoom;
	game.removeRoom   = RemoveRoom;
	game.getObjectRow = GetObjectRow;
	game.getLevelRow  = GetLevelRow;
	game.getString    = GetString;
	game.act          = &g_act;
	game.tables       = &g_tables;
	TestTargets(game);
	TestRoutes();
	TestDrawing(count > 1 ? arguments[1] : nullptr);
	TestWalking(count > 1 ? arguments[1] : nullptr);
	puts(g_failures ? "FAILED" : "targets test passed");
	return g_failures != 0;
}
