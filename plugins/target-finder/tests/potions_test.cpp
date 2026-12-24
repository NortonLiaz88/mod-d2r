// Runs the potion organizer against a small fake game.
#include "../src/potions.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace d2;
using target_finder::ItemCode;
using target_finder::PotionAction;
using target_finder::PotionOrganizer;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

constexpr uint32_t FIELD = 2, TOWN = 1;
constexpr uint8_t  PAGE_NONE = 0xFF, PAGE_STASH = 4;

struct Item {
	Unit     unit {};
	uint32_t code     = 0;
	uint8_t  page     = PAGE_NONE;
	int      distance = 0;
	bool     blocked  = false;
};

static std::vector<Item*>       g_items;
static Unit*                    g_belt[BELT_SLOTS];
static Unit*                    g_cells[40];
static ItemGrid                 g_grids[3];
static Inventory                g_inventory;
static Unit                     g_player;
static Room1                    g_room, g_otherRoom;
static Room1*                   g_rooms[] = { &g_room, &g_otherRoom };
static Unit*                    g_cursor  = nullptr;
static uint32_t                 g_panels[0x26];
static int                      g_life = 100, g_mana = 100;
static bool                     g_answers = true;  // the game does what the plugin asks
static std::vector<std::string> g_sent;

static auto ItemOf(Unit* unit) -> Item& { return *reinterpret_cast<Item*>(unit); }
static auto Type(uint32_t code) -> uint32_t { return code & 0xFF; }

static auto __stdcall GetCursorItem(Inventory*) -> Unit* { return g_cursor; }
static auto __stdcall GetNextItem(Unit* unit) -> Unit* {
	bool found = unit == nullptr;
	for (auto* item : g_items) {
		if (found && item->page != PAGE_NONE) return &item->unit;
		found = found || &item->unit == unit;
	}
	return nullptr;
}
static auto __stdcall GetFirstItem(Inventory*) -> Unit* { return GetNextItem(nullptr); }
static auto __stdcall GetPage(Unit* unit) -> uint8_t { return ItemOf(unit).page; }
static auto __stdcall GetCode(Unit* unit) -> uint32_t { return ItemOf(unit).code; }
static auto __stdcall GetBeltItem(Inventory*, int slot) -> Unit* { return g_belt[slot]; }
static auto __stdcall FindBeltSlot(Inventory*, Unit* unit, int* slot) -> int {  // like the game: over the same type, then an empty column
	for (int column = 0; column < BELT_COLUMNS; ++column) {
		if (!g_belt[column] || Type(ItemOf(g_belt[column]).code) != Type(ItemOf(unit).code)) continue;
		for (*slot = column; *slot < BELT_SLOTS; *slot += BELT_COLUMNS)
			if (!g_belt[*slot]) return 1;
	}
	for (*slot = 0; *slot < BELT_COLUMNS; ++*slot)
		if (!g_belt[*slot]) return 1;
	return 0;
}
static auto __stdcall GetMaxLife(Unit*) -> int { return 100 << 8; }
static auto __stdcall GetMaxMana(Unit*) -> int { return 100 << 8; }
static auto __stdcall GetStat(Unit*, int stat, int) -> int { return (stat == STAT_LIFE ? g_life : g_mana) << 8; }
static auto __stdcall GetDistance(Unit*, Unit* unit) -> int { return ItemOf(unit).distance; }
static auto __stdcall IsBlocked(Unit*, Unit* unit, uint32_t) -> int { return ItemOf(unit).blocked; }
static auto __fastcall IsBusy(Unit*) -> int { return 0; }

static void RemoveFromGround(Unit* unit) {
	for (auto* room : g_rooms)
		for (auto** link = &room->firstUnit; *link; link = &(*link)->nextInRoom)
			if (*link == unit) {
				*link = unit->nextInRoom;
				return;
			}
}
static void PutInBelt(Unit* unit, int slot) {
	g_belt[slot]      = unit;
	unit->mode        = 2;
	ItemOf(unit).page = PAGE_NONE;
}
static void Send(uint32_t command, uint32_t id) {
	g_sent.push_back(std::to_string(command) + ":" + std::to_string(id));
	if (!g_answers) return;
	for (auto* item : g_items) {
		if (item->unit.id != id) continue;
		int        slot = 0;
		const bool fits = FindBeltSlot(nullptr, &item->unit, &slot) != 0;
		if (command == COMMAND_PICK_UP) RemoveFromGround(&item->unit);
		if (fits) PutInBelt(&item->unit, slot);
		else item->page = PAGE_BACKPACK, item->unit.mode = ITEM_STORED;
	}
}
static void __fastcall SendId(uint32_t command, uint32_t id) {
	CHECK(command == COMMAND_MOVE_TO_BELT);
	Send(command, id);
}
static void __fastcall SendUnit(uint32_t command, uint32_t type, uint32_t id, uint32_t option) {
	CHECK(command == COMMAND_PICK_UP && type == UNIT_ITEM && option == 0);
	Send(command, id);
}

static const PotionApi GAME { GetCursorItem, GetFirstItem, GetNextItem, GetPage, GetCode, GetBeltItem, FindBeltSlot, GetMaxLife,
	GetMaxMana, GetStat, GetDistance, IsBlocked, IsBusy, SendId, SendUnit, g_panels };

static void Reset() {
	for (auto* item : g_items) delete item;
	g_items.clear();
	g_sent.clear();
	std::fill(std::begin(g_belt), std::end(g_belt), nullptr);
	std::fill(std::begin(g_cells), std::end(g_cells), nullptr);
	std::fill(std::begin(g_panels), std::end(g_panels), 0);
	g_grids[BACKPACK_GRID] = { {}, 10, 4, g_cells };
	g_inventory.grids      = g_grids;
	g_inventory.gridCount  = 3;
	g_player.inventory     = &g_inventory;
	g_room = g_otherRoom   = {};
	g_room.neighbors       = g_rooms;
	g_room.neighborCount   = 2;
	g_cursor               = nullptr;
	g_life = g_mana        = 100;
	g_answers              = true;
}
static auto Add(const char (&code)[5]) -> Item* {
	auto* item      = new Item;
	item->unit.type = UNIT_ITEM;
	item->unit.id   = static_cast<uint32_t>(g_items.size() + 1);
	item->code      = ItemCode(code);
	g_items.push_back(item);
	return item;
}
static void Stored(const char (&code)[5], uint8_t page = PAGE_BACKPACK) { Add(code)->page = page; }
static auto Ground(const char (&code)[5], int distance = 2, Room1& room = g_room) -> Item* {
	auto* item            = Add(code);
	item->unit.mode       = ITEM_ON_GROUND;
	item->distance        = distance;
	item->unit.nextInRoom = room.firstUnit;
	room.firstUnit        = &item->unit;
	return item;
}
static void Belt(const char (&code)[5], int slot) { PutInBelt(&Add(code)->unit, slot); }

static uint32_t g_now = 0xFFFFFF00;  // the clock of Windows goes back to 0 after 49 days
static void Run(PotionOrganizer& organizer, uint32_t level = FIELD, int milliseconds = 10000) {
	for (int i = 0; i < milliseconds; i += 40) organizer.Update(GAME, &g_player, &g_room, level, g_now += 40);
}
using Sent = std::vector<std::string>;

static void TestKinds() {
	const auto is = [](const char (&code)[5], int type, int tier) {
		const auto kind = target_finder::KindOf(ItemCode(code));
		return kind && kind->type == type && kind->tier == tier;
	};
	CHECK(is("hp1 ", 0, 1) && is("hp5 ", 0, 5) && is("mp3 ", 1, 3) && is("rvs ", 2, 1) && is("rvl ", 2, 2));
	for (const auto code : { ItemCode("hp6 "), ItemCode("hp0 "), ItemCode("hpo "), ItemCode("vps "), ItemCode("tsc "), ItemCode("hp1x") }) CHECK(!target_finder::KindOf(code));
}

static void TestCount() {
	Reset();
	PotionOrganizer organizer;
	Belt("hp1 ", 0), Belt("hp2 ", 4), Belt("mp1 ", 1), Belt("rvs ", 2), Belt("tsc ", 3);
	Stored("hp5 ", PAGE_STASH);
	Run(organizer, FIELD, 40);
	CHECK(organizer.Count(target_finder::Life) == 2 && organizer.Count(target_finder::Mana) == 1 && organizer.Count(target_finder::Rejuvenation) == 1);
	CHECK(g_sent.empty());
}

static void TestMoveToBelt() {
	Reset();
	PotionOrganizer organizer;
	Belt("hp1 ", 0), Belt("mp1 ", 1), Belt("rvs ", 2), Belt("tsc ", 3);
	Stored("hp3 "), Stored("hp1 "), Stored("mp2 "), Stored("hp5 ", PAGE_STASH);
	Run(organizer, TOWN);
	CHECK((g_sent == Sent { "99:6", "99:7", "99:5" }));  // the weakest first, and never from the stash
	CHECK(organizer.Count(target_finder::Life) == 3 && organizer.Count(target_finder::Mana) == 2);

	// The mana column gets empty. A life potion does not take its place, but a mana potion does.
	g_sent.clear();
	g_belt[1] = g_belt[5] = nullptr;
	g_belt[12]            = &Add("hp1 ")->unit;
	Stored("hp1 ");
	Run(organizer, TOWN);
	CHECK(g_sent.empty());
	Stored("mp1 ");
	Run(organizer, TOWN);
	CHECK(g_sent.size() == 1 && g_belt[1] && ItemOf(g_belt[1]).code == ItemCode("mp1 "));
}

static void TestPickUp() {
	Reset();
	PotionOrganizer organizer;
	organizer.settings.wanted[target_finder::Life] = 2;
	Ground("hp1 "), Ground("hp4 ", 3, g_otherRoom), Ground("hp5 ", 9), Ground("mp1 ")->blocked = true;
	Ground("hp1 "), Ground("tsc "), Ground("rvl ", 4);
	Run(organizer, TOWN);
	CHECK(g_sent.empty());
	Run(organizer);
	CHECK((g_sent == Sent { "22:2", "22:7", "22:5" }));  // stops at 2 life potions
	CHECK(organizer.Count(target_finder::Life) == 2 && organizer.Count(target_finder::Rejuvenation) == 1);

	// A potion that the player drops stays on the ground.
	g_sent.clear();
	auto* dropped = g_belt[0];
	g_belt[0]     = nullptr;
	dropped->mode = ITEM_ON_GROUND;
	dropped->nextInRoom = g_room.firstUnit;
	g_room.firstUnit    = dropped;
	Run(organizer);
	CHECK(std::find(g_sent.begin(), g_sent.end(), "22:" + std::to_string(dropped->id)) == g_sent.end());
}

static void TestNoPlace() {
	Reset();
	PotionOrganizer organizer;
	for (int slot = 0; slot < BELT_SLOTS; ++slot) Belt("rvs ", slot);
	auto* other = &Add("cap ")->unit;
	std::fill(std::begin(g_cells), std::end(g_cells), other);
	Ground("hp1 ");
	Run(organizer);
	CHECK(g_sent.empty());
	g_cells[7] = nullptr;
	Run(organizer);
	CHECK(g_sent.size() == 1);
}

static void TestNoAnswer() {
	Reset();
	PotionOrganizer organizer;
	g_answers = false;
	Ground("hp1 ");
	Run(organizer, FIELD, 30000);
	CHECK(g_sent.size() == 1);  // it does not insist
	Run(organizer, FIELD, 60000);
	CHECK(g_sent.size() == 2);
}

static void TestWaits() {
	const auto blockedBy = [](auto change) {
		Reset();
		PotionOrganizer organizer;
		Ground("hp1 "), Stored("mp1 ");
		change(organizer);
		Run(organizer);
		return g_sent.empty();
	};
	CHECK(!blockedBy([](PotionOrganizer&) {}));
	CHECK(blockedBy([](PotionOrganizer& organizer) { organizer.settings.enabled = false; }));
	CHECK(blockedBy([](PotionOrganizer&) { g_cursor = &g_items[0]->unit; }));
	CHECK(blockedBy([](PotionOrganizer&) { g_life = 0; }));
	for (const int panel : PANELS) CHECK(blockedBy([&](PotionOrganizer&) { g_panels[panel] = 1; }));
	CHECK(!blockedBy([](PotionOrganizer&) { g_panels[0x0A] = 1; }));  // the automap
}

static void TestWasted() {
	Reset();
	PotionOrganizer organizer;
	const auto      wasted = [&](const char (&code)[5], int life, int mana) {
		g_life = life, g_mana = mana;
		return organizer.IsWasted(GAME, &g_player, &Add(code)->unit);
	};
	CHECK(wasted("hp1 ", 100, 10) && wasted("hp5 ", 95, 10) && !wasted("hp1 ", 94, 100));
	CHECK(wasted("mp1 ", 10, 100) && !wasted("mp5 ", 100, 94));
	CHECK(wasted("rvs ", 100, 95) && !wasted("rvs ", 50, 100) && !wasted("rvl ", 100, 50));
	CHECK(!wasted("tsc ", 100, 100) && !wasted("vps ", 100, 100));
	organizer.settings.fullPercent = 0;
	CHECK(!wasted("hp1 ", 100, 100));
	organizer.settings = {};
	organizer.settings.enabled = false;
	CHECK(!wasted("hp1 ", 100, 100));
}

int main() {
	TestKinds();
	TestCount();
	TestMoveToBelt();
	TestPickUp();
	TestNoPlace();
	TestNoAnswer();
	TestWaits();
	TestWasted();
	puts(g_failures == 0 ? "potions: all tests passed" : "potions: tests failed");
	return g_failures != 0;
}
