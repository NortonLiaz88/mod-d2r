// Runs the backpack sorter against a small fake game, with many random backpacks.
#include "../src/backpack.h"

#include <cstdio>
#include <random>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

constexpr int WIDTH = 10, HEIGHT = 4;

static Unit              g_units[64];
static Box               g_boxes[64];
static Unit*             g_cells[WIDTH * HEIGHT];
static ItemGrid          g_grids[3];
static Inventory         g_inventory;
static Unit              g_player;
static Unit*             g_cursor = nullptr;
static uint32_t          g_panels[0x26];
static bool              g_answers = true;
static int               g_placed  = 0;

static void Fill(const Box& box, Unit* unit) {
	for (int y = box.y; y < box.y + box.height; ++y)
		for (int x = box.x; x < box.x + box.width; ++x) {
			CHECK(x < WIDTH && y < HEIGHT && (!unit || !g_cells[y * WIDTH + x]));
			g_cells[y * WIDTH + x] = unit;
		}
}
static auto __stdcall GetCursorItem(Inventory*) -> Unit* { return g_cursor; }
static void __fastcall SendId(uint32_t command, uint32_t id) {
	CHECK(command == COMMAND_HOLD_FROM_BACKPACK && !g_cursor);
	if (!g_answers) return;
	Fill(g_boxes[id], nullptr);
	g_cursor = &g_units[id];
}
static void __fastcall SendIdAndPlace(uint32_t command, uint32_t id, uint32_t x, uint32_t y, uint32_t page) {
	CHECK(command == COMMAND_PLACE_IN_BACKPACK && g_cursor == &g_units[id] && page == PAGE_BACKPACK);
	g_boxes[id].x = static_cast<int>(x);
	g_boxes[id].y = static_cast<int>(y);
	Fill(g_boxes[id], g_cursor);
	g_cursor = nullptr;
	++g_placed;
}

static auto MakeGame() -> ItemApi {
	ItemApi game {};
	game.getCursorItem  = GetCursorItem;
	game.sendId         = SendId;
	game.sendIdAndPlace = SendIdAndPlace;
	game.panels         = g_panels;
	return game;
}
static const ItemApi GAME = MakeGame();

static int g_count = 0;
static void Reset() {
	std::fill(std::begin(g_cells), std::end(g_cells), nullptr);
	std::fill(std::begin(g_panels), std::end(g_panels), 0);
	g_grids[BACKPACK_GRID] = { {}, WIDTH, HEIGHT, g_cells };
	g_inventory.grids      = g_grids;
	g_inventory.gridCount  = 3;
	g_player.inventory     = &g_inventory;
	g_cursor               = nullptr;
	g_answers              = true;
	g_count = g_placed     = 0;
}
static void Add(int x, int y, int width, int height, uint32_t code) {
	const auto id = static_cast<uint32_t>(++g_count);
	g_units[id].id  = id;
	g_units[id].row = code;
	g_boxes[id]     = { id, code, x, y, width, height };
	Fill(g_boxes[id], &g_units[id]);
}

static uint32_t g_now = 0xFFFFFF00;
static auto Run(BackpackSorter& sorter, bool mousePressed = false) -> BackpackSorter::Result {
	for (int i = 0; i < 5000; ++i) {
		const auto result = sorter.Update(GAME, &g_player, mousePressed, g_now += 40);
		if (result != BackpackSorter::Result::Busy) return result;
	}
	return BackpackSorter::Result::Busy;
}

static void TestRandom() {
	std::mt19937 random(7);
	constexpr int SIZES[][2] = { { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 2 }, { 1, 3 }, { 2, 2 }, { 2, 3 }, { 2, 4 }, { 1, 4 }, { 2, 1 } };
	int  better = 0, most = 0, total = 0, again = 0;
	const auto start = GetTickCount();
	for (int round = 0; round < 400; ++round) {
		Reset();
		const int wanted = 3 + static_cast<int>(random() % 22);
		for (int tries = 0; tries < 200 && g_count < wanted; ++tries) {
			const auto& size = SIZES[random() % std::size(SIZES)];
			const Box   box { 0, 0, static_cast<int>(random() % WIDTH), static_cast<int>(random() % HEIGHT), size[0], size[1] };
			if (ReadLayout(&g_inventory).IsFree(box)) Add(box.x, box.y, box.width, box.height, size[0] * 10 + size[1] + 100 * (random() % 3));
		}
		const auto     before = MeasureFreeSpace(ReadLayout(&g_inventory));
		BackpackSorter sorter;
		const int      moves = sorter.Start(&g_inventory, g_now);
		most                 = std::max(most, moves);
		if (moves > 0) {
			++better;
			total += moves;
			CHECK(Run(sorter) == BackpackSorter::Result::Done && g_placed == moves);
			CHECK(MeasureFreeSpace(ReadLayout(&g_inventory)) > before);
		}
		const auto after = ReadLayout(&g_inventory);
		CHECK(static_cast<int>(after.boxes.size()) == g_count && !g_cursor);
		for (const auto& box : after.boxes) CHECK(box == g_boxes[box.id]);
		if (sorter.Start(&g_inventory, g_now) > 0) ++again;  // the new places can give it a better idea
	}
	printf("backpack: %d of 400 improved, %d moves on average and %d at most, %lu ms\n", better, total / better, most, GetTickCount() - start);
	CHECK(better > 200 && again < 20);
}

static void TestInterruptions() {
	const auto setUp = [] {
		Reset();
		for (int x = 0; x < WIDTH; x += 2) Add(x, 1, 1, 1, 1);
	};
	BackpackSorter sorter;
	setUp();
	CHECK(sorter.Start(&g_inventory, g_now) > 0);
	CHECK(Run(sorter, true) == BackpackSorter::Result::Stopped && g_placed == 0);  // the mouse button stays down

	setUp();
	g_answers = false;
	sorter.Start(&g_inventory, g_now);
	CHECK(Run(sorter) == BackpackSorter::Result::Stopped && !sorter.IsActive());

	setUp();
	sorter.Start(&g_inventory, g_now);
	while (g_placed < 1) sorter.Update(GAME, &g_player, false, g_now += 40);
	sorter.Update(GAME, &g_player, false, g_now += 40);
	for (int i = 0, added = 0; i < WIDTH * HEIGHT && added < 2; ++i) {  // new items take free squares
		const int x = i / HEIGHT, y = i % HEIGHT;
		if (g_cells[y * WIDTH + x]) continue;
		Add(x, y, 1, 1, 9);
		++added;
	}
	CHECK(Run(sorter) == BackpackSorter::Result::Done);
	CHECK(ReadLayout(&g_inventory).boxes.size() == 7);

	setUp();
	sorter.Start(&g_inventory, g_now);
	g_panels[PANEL_INVENTORY] = 1;
	CHECK(Run(sorter) == BackpackSorter::Result::Done);
	setUp();
	sorter.Start(&g_inventory, g_now);
	g_panels[0x19] = 1;
	CHECK(Run(sorter) == BackpackSorter::Result::Stopped && g_placed == 0);
}

int main() {
	TestRandom();
	TestInterruptions();
	puts(g_failures == 0 ? "backpack: all tests passed" : "backpack: tests failed");
	return g_failures != 0;
}
