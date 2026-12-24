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
constexpr uint8_t  PAGE_NONE = 0xFF;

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
static int                      g_slotCount = BELT_SLOTS;
static int                      g_gold = 0;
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
		for (*slot = column; *slot < g_slotCount; *slot += BELT_COLUMNS)
			if (!g_belt[*slot]) return 1;
	}
	for (*slot = 0; *slot < BELT_COLUMNS; ++*slot)
		if (!g_belt[*slot]) return 1;
	return 0;
}
static auto __stdcall GetMaxLife(Unit*) -> int { return 100 << 8; }
static auto __stdcall GetMaxMana(Unit*) -> int { return 100 << 8; }
static auto __stdcall GetStat(Unit*, int stat, int) -> int { return stat == STAT_GOLD ? g_gold : (stat == STAT_LIFE ? g_life : g_mana) << 8; }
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
static void PutInBackpack(Unit* unit, int square) {
	CHECK(square < 40 && !g_cells[square]);
	g_cells[square]   = unit;
	unit->mode        = ITEM_STORED;
	ItemOf(unit).page = PAGE_BACKPACK;
}
static void Send(uint32_t command, uint32_t id, const std::string& place = "") {
	g_sent.push_back(std::to_string(command) + ":" + std::to_string(id) + place);
	if (!g_answers) return;
	for (auto* item : g_items) {
		if (item->unit.id != id) continue;
		if (command == COMMAND_DROP) {
			CHECK(g_cursor == &item->unit);
			g_cursor              = nullptr;
			item->unit.mode       = ITEM_ON_GROUND;
			item->unit.nextInRoom = g_room.firstUnit;
			g_room.firstUnit      = &item->unit;
			return;
		}
		CHECK(!g_cursor);
		if (command == COMMAND_HOLD_FROM_BELT || command == COMMAND_HOLD_FROM_BACKPACK) {
			CHECK(item->unit.mode == (command == COMMAND_HOLD_FROM_BELT ? 2u : ITEM_STORED));
			for (int slot = 0; slot < BELT_SLOTS; ++slot) {
				if (g_belt[slot] != &item->unit) continue;
				for (; slot + BELT_COLUMNS < BELT_SLOTS; slot += BELT_COLUMNS) g_belt[slot] = g_belt[slot + BELT_COLUMNS];  // the column goes down
				g_belt[slot] = nullptr;
			}
			std::replace(std::begin(g_cells), std::end(g_cells), &item->unit, static_cast<Unit*>(nullptr));
			g_cursor        = &item->unit;
			item->unit.mode = 4;
			item->page      = PAGE_NONE;
			return;
		}
		int        slot = 0;
		const bool fits = FindBeltSlot(nullptr, &item->unit, &slot) != 0;
		if (command == COMMAND_PICK_UP) RemoveFromGround(&item->unit);
		if (item->code == ItemCode("gld ")) return;
		if (fits) PutInBelt(&item->unit, slot);
		else PutInBackpack(&item->unit, static_cast<int>(std::find(std::begin(g_cells), std::end(g_cells), nullptr) - g_cells));
	}
}
static void __fastcall SendId(uint32_t command, uint32_t id) {
	CHECK(command == COMMAND_MOVE_TO_BELT || command == COMMAND_HOLD_FROM_BELT || command == COMMAND_HOLD_FROM_BACKPACK || command == COMMAND_DROP);
	Send(command, id);
}
static void __fastcall SendUnit(uint32_t command, uint32_t type, uint32_t id, uint32_t option) {
	CHECK(command == COMMAND_PICK_UP && type == UNIT_ITEM && option == 0);
	Send(command, id);
}

static void __fastcall SendIdAndSlot(uint32_t command, uint32_t id, uint32_t slot) {
	CHECK(command == COMMAND_PLACE_IN_BELT && g_cursor && g_cursor->id == id && slot < static_cast<uint32_t>(g_slotCount));
	g_sent.push_back("35:" + std::to_string(id) + ">" + std::to_string(slot));
	if (g_answers && !g_belt[slot]) PutInBelt(std::exchange(g_cursor, nullptr), slot);
}
static void __fastcall SendIdAndPlace(uint32_t command, uint32_t id, uint32_t x, uint32_t y, uint32_t page) {
	CHECK(command == COMMAND_PLACE_IN_BACKPACK && g_cursor && g_cursor->id == id && x < 10 && y < 4 && page == 0);
	g_sent.push_back("24:" + std::to_string(id) + ">" + std::to_string(x) + "," + std::to_string(y));
	if (g_answers) PutInBackpack(std::exchange(g_cursor, nullptr), static_cast<int>(y * 10 + x));
}
static auto __stdcall GetWornItem(Inventory*, int place) -> Unit* {
	CHECK(place == BODY_BELT);
	return nullptr;
}
static auto __stdcall GetBeltType(Unit*) -> uint32_t { return 0; }
static void __stdcall GetBeltRow(uint32_t type, int, BeltRow* row) {
	CHECK(type == NO_BELT);
	row->slotCount = static_cast<uint8_t>(g_slotCount);
}

static auto __stdcall GetGoldLimit(Unit*) -> int { return 1000; }
static int  g_alignment = 0;
static auto __stdcall GetAlignment(Unit*) -> int { return g_alignment; }

static const ItemApi GAME { GetCursorItem, GetFirstItem, GetNextItem, GetPage, GetCode, GetBeltItem, FindBeltSlot, GetMaxLife,
	GetMaxMana, GetStat, GetDistance, IsBlocked, IsBusy, SendId, SendUnit, g_panels,
	SendIdAndSlot, SendIdAndPlace, GetWornItem, GetBeltType, GetBeltRow, GetGoldLimit, GetAlignment };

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
	g_slotCount            = BELT_SLOTS;
}
static auto Add(const char (&code)[5]) -> Item* {
	auto* item      = new Item;
	item->unit.type = UNIT_ITEM;
	item->unit.id   = static_cast<uint32_t>(g_items.size() + 1);
	item->code      = ItemCode(code);
	g_items.push_back(item);
	return item;
}
static void Stored(const char (&code)[5], uint8_t page = PAGE_BACKPACK) {
	auto* item = Add(code);
	item->page = page;
	if (page == PAGE_BACKPACK) *std::find(std::begin(g_cells), std::end(g_cells), nullptr) = &item->unit;
}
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
static void Run(PotionOrganizer& organizer, uint32_t level = FIELD, int milliseconds = 10000, bool mousePressed = false) {
	for (int i = 0; i < milliseconds; i += 40) organizer.Update(GAME, &g_player, &g_room, level, mousePressed, g_now += 40);
}
using Sent = std::vector<std::string>;

static auto AnyColumn() -> PotionOrganizer {
	PotionOrganizer organizer;
	for (auto& column : organizer.settings.columns) column.reset();
	return organizer;
}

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
	PotionOrganizer organizer = AnyColumn();
	Belt("hp1 ", 0), Belt("hp2 ", 4), Belt("mp1 ", 1), Belt("rvs ", 2), Belt("tsc ", 3);
	Stored("hp5 ", PAGE_STASH);
	Run(organizer, FIELD, 40);
	CHECK(organizer.Count(target_finder::Life) == 2 && organizer.Count(target_finder::Mana) == 1 && organizer.Count(target_finder::Rejuvenation) == 1);
	CHECK(g_sent.empty());
}

static void TestMoveToBelt() {
	Reset();
	PotionOrganizer organizer = AnyColumn();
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
	PotionOrganizer organizer = AnyColumn();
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

static auto BeltText() -> std::string {  // one letter for each slot, from the lowest row
	std::string text;
	for (int slot = 0; slot < g_slotCount; ++slot) text += g_belt[slot] ? static_cast<char>(ItemOf(g_belt[slot]).code & 0xFF) : '.';
	return text;
}

static void TestColumns() {
	// Like the belt in the first version: life in the last column.
	Reset();
	g_slotCount = 12;
	PotionOrganizer organizer;
	for (const int slot : { 0, 1, 3, 4, 5, 7, 8, 9, 11 }) Belt("hp3 ", slot);
	Belt("mp1 ", 2);
	Stored("mp2 "), Stored("mp2 "), Stored("rvl ");
	Run(organizer, TOWN, 4000, true);
	CHECK(BeltText() == "hhmhhhmhhhmh");  // while a mouse button is down, only the direct command
	Run(organizer, TOWN, 20000);
	CHECK(BeltText() == "hhm.hhm.hhm." && !g_cursor);  // three life potions went to the backpack
	CHECK(organizer.Count(target_finder::Life) == 9 && organizer.Count(target_finder::Mana) == 3);
	const auto sent = g_sent.size();
	Run(organizer, TOWN, 90000);
	CHECK(g_sent.size() == sent);  // it rests
	Stored("mp1 "), Stored("mp1 ");
	Run(organizer, TOWN);
	CHECK(BeltText() == "hhmmhhmmhhm." && !g_cursor);

	// The first columns are empty, and the game would put mana there.
	Reset();
	organizer = {};
	Stored("mp1 "), Stored("mp1 ");
	Run(organizer, TOWN);
	CHECK(BeltText() == "..m...m........." && !g_cursor);
	CHECK((g_sent == Sent { "25:1", "35:1>2", "99:2" }));

	// Rejuvenation has no column, so it goes to the backpack.
	Reset();
	organizer = {};
	Ground("rvl ");
	Run(organizer);
	CHECK((g_sent == Sent { "22:1", "36:1", "24:1>0,0" }) && organizer.Count(target_finder::Rejuvenation) == 1);

	// Without a better place, a potion stays where it is.
	Reset();
	organizer = {};
	auto* other = &Add("cap ")->unit;
	std::fill(std::begin(g_cells), std::end(g_cells), other);
	Belt("mp1 ", 0), Belt("tsc ", 1), Belt("rvs ", 2), Belt("hp1 ", 3);
	Run(organizer, TOWN);
	CHECK(g_sent.empty());

	// The player opens a panel, and the game did not give the potion. The clicks come back.
	Reset();
	organizer = {};
	g_answers = false;
	Belt("hp1 ", 3);
	Run(organizer, TOWN, 40);
	CHECK(organizer.IsHolding(g_now));
	g_panels[PANEL_INVENTORY] = 1;
	Run(organizer, TOWN, 2000);
	CHECK(!organizer.IsHolding(g_now));

	// The game does not answer while the potion is on the cursor.
	Reset();
	organizer = {};
	Belt("hp1 ", 3);
	organizer.Update(GAME, &g_player, &g_room, TOWN, false, g_now += 40);
	CHECK(g_cursor && organizer.IsHolding(g_now));
	g_answers = false;
	Run(organizer, TOWN, 30000);
	CHECK(!organizer.IsHolding(g_now) && g_sent.size() == 6);  // it gives up, and the player can place it
}

static void TestNoPlace() {
	Reset();
	PotionOrganizer organizer = AnyColumn();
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

static void TestGold() {
	Reset();
	PotionOrganizer organizer;
	Ground("gld "), Ground("gld ", 9), Ground("hp1 "), Ground("gld ", 4);
	Run(organizer, TOWN);
	CHECK(g_sent.empty());
	Run(organizer);
	CHECK((g_sent == Sent { "22:3", "22:4", "22:1" }));  // the potion first
	g_sent.clear();
	Ground("gld ");
	g_gold = 1000;  // the character cannot carry more
	Run(organizer);
	CHECK(g_sent.empty());
	g_gold                  = 0;
	organizer.settings.gold = false;
	Run(organizer);
	CHECK(g_sent.empty());
}

static void TestReplace() {
	const auto start = [](PotionOrganizer& organizer) {
		Reset();
		organizer                                      = PotionOrganizer {};
		organizer.settings.wanted[target_finder::Life] = 3;
		Belt("hp3 ", 0), Belt("hp1 ", 1), Belt("hp2 ", 4);
	};
	PotionOrganizer organizer;

	// The weakest one goes, and the strong one comes. Then the second weakest.
	start(organizer);
	Ground("hp4 "), Ground("hp2 "), Ground("mp1 ");
	organizer.settings.wanted[target_finder::Mana] = 0;
	Run(organizer, TOWN);
	CHECK(g_sent.empty());
	Run(organizer, FIELD, 4000, true);
	CHECK(g_sent.empty());  // a mouse button is down
	Run(organizer, FIELD, 30000);
	CHECK(g_sent.size() == 3 && g_sent[0] == "36:2" && g_sent[1] == "23:2" && g_sent[2] == "22:4");  // after that, nothing is weaker than the ones carried
	CHECK(organizer.Count(target_finder::Life) == 3 && !g_cursor);
	Ground("hp5 ");
	Run(organizer, FIELD, 30000);
	CHECK(organizer.Count(target_finder::Life) == 3 && g_sent.size() == 6 && g_sent[3] == "36:3");

	// With more than the wanted number, and a full backpack.
	start(organizer);
	organizer.settings.wanted[target_finder::Life] = 2;
	auto* other = &Add("cap ")->unit;
	std::fill(std::begin(g_cells), std::end(g_cells), other);
	Ground("hp5 ");
	Run(organizer);
	CHECK((g_sent == Sent { "36:2", "23:2", "22:5" }) && organizer.Count(target_finder::Life) == 3);

	// Off, or with nothing better.
	start(organizer);
	organizer.settings.replace = false;
	Ground("hp5 ");
	Run(organizer);
	CHECK(g_sent.empty());
	start(organizer);
	Ground("hp1 "), Ground("hp5 ", 9);
	Run(organizer);
	CHECK(g_sent.empty());

	// A living monster near delays it, but the mercenary does not.
	start(organizer);
	Ground("hp5 ");
	auto* monster      = Ground("    ", 15);
	monster->unit.type = UNIT_MONSTER;
	monster->unit.row  = 19;
	monster->unit.mode = 1;
	Run(organizer);
	CHECK(g_sent.empty() && organizer.MonsterNearby() == 19);
	g_alignment = ALIGNMENT_GOOD;
	Run(organizer);
	CHECK(g_sent.size() == 3 && organizer.MonsterNearby() == -1);
	g_alignment = 0;
	start(organizer);
	Ground("hp5 ");
	monster            = Ground("    ", 15);
	monster->unit.type = UNIT_MONSTER;
	monster->unit.mode = MONSTER_DEAD;
	Run(organizer);
	CHECK(g_sent.size() == 3);

	// The strong one disappears while the weak one is on the cursor. The weak one goes back.
	start(organizer);
	auto* strong = Ground("hp5 ");
	organizer.Update(GAME, &g_player, &g_room, FIELD, false, g_now += 40);
	CHECK(g_cursor);
	RemoveFromGround(&strong->unit);
	Run(organizer);
	CHECK(!g_cursor && organizer.Count(target_finder::Life) == 3 && g_sent.size() == 2);

	// The game does not drop the weak one. It gives up without taking the clicks forever.
	start(organizer);
	Ground("hp5 ");
	organizer.Update(GAME, &g_player, &g_room, FIELD, false, g_now += 40);
	g_answers = false;
	Run(organizer, FIELD, 30000);
	CHECK(!organizer.IsHolding(g_now) && g_sent[1] == "23:2" && g_sent[2] == "23:2" && g_sent.size() == 6);
	g_answers = true;
	PutInBelt(std::exchange(g_cursor, nullptr), 1);
	Run(organizer, FIELD, 10000);
	CHECK(g_sent.size() == 6);  // it does not start again soon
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
	TestColumns();
	TestNoPlace();
	TestGold();
	TestReplace();
	TestNoAnswer();
	TestWaits();
	TestWasted();
	puts(g_failures == 0 ? "potions: all tests passed" : "potions: tests failed");
	return g_failures != 0;
}
