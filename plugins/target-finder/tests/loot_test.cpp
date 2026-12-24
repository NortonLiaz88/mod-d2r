// Tests the loot filter with fake items on the ground.
#include "../src/loot.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

struct Item {
	Unit               unit {};
	uint32_t           code = 0, quality = NORMAL, flags = 0;
	std::vector<int>   types;
	std::map<int, int> stats;
	int                x = 0, y = 0;
	bool               carried = false;
};

static std::vector<std::unique_ptr<Item>> g_items;
static uint8_t                            g_row[0x1A8];
static Item                               g_player;
static Inventory                          g_inventory;
static Room1                              g_room;
static Room1*                             g_rooms[] = { &g_room };

static auto Of(Unit* unit) -> Item& { return *reinterpret_cast<Item*>(unit); }
static auto __stdcall GetNextItem(Unit* unit) -> Unit* {
	bool found = unit == nullptr;
	for (auto& item : g_items) {
		if (found && item->carried) return &item->unit;
		found = found || &item->unit == unit;
	}
	return nullptr;
}
static auto __stdcall GetFirstItem(Inventory*) -> Unit* { return GetNextItem(nullptr); }
static auto __stdcall GetCode(Unit* unit) -> uint32_t { return Of(unit).code; }
static auto __stdcall GetStat(Unit* unit, int stat, int) -> int { return Of(unit).stats.contains(stat) ? Of(unit).stats[stat] : 0; }
static auto __stdcall GetQuality(Unit* unit) -> uint32_t { return Of(unit).quality; }
static auto __stdcall GetFlags(Unit* unit, uint32_t mask, int, const char*) -> uint32_t { return Of(unit).flags & mask; }
static auto __stdcall IsType(Unit* unit, int type) -> int {
	const auto& types = Of(unit).types;
	return std::find(types.begin(), types.end(), type) != types.end();
}
static auto __stdcall GetItemRow(uint32_t) -> const uint8_t* { return g_row; }
static auto __stdcall GetItemLevel(Unit*) -> int { return 85; }
static auto __stdcall UnitX(Unit* unit) -> int { return Of(unit).x; }
static auto __stdcall UnitY(Unit* unit) -> int { return Of(unit).y; }

static ItemApi g_api;
static HintApi g_game;
static LootApi g_loot;
static DrawApi g_draw;

static auto Add(const char (&code)[5], std::vector<int> types, uint32_t quality = NORMAL, uint32_t flags = 0, std::map<int, int> stats = {}) -> Item& {
	static uint32_t id = 0;
	auto&           item = *g_items.emplace_back(std::make_unique<Item>());
	item.unit.type = UNIT_ITEM, item.unit.id = ++id, item.unit.mode = ITEM_ON_GROUND;
	item.code = ItemCode(code), item.types = std::move(types), item.quality = quality, item.flags = flags, item.stats = std::move(stats);
	return item;
}
static auto Read(Item& item) -> Loot { return ReadLoot(g_api, g_game, g_loot, &item.unit); }

static void PlaceOnGround() {
	Unit** next = &g_room.firstUnit;
	for (auto& item : g_items) {
		if (item->carried) continue;
		*next = &item->unit;
		next  = &item->unit.nextInRoom;
	}
	*next = nullptr;
}

int main() {
	g_api.getFirstItem = GetFirstItem, g_api.getNextItem = GetNextItem, g_api.getCode = GetCode, g_api.getStat = GetStat;
	g_game.getQuality = GetQuality, g_game.getFlags = GetFlags, g_game.isType = IsType, g_game.getItemRow = GetItemRow;
	g_loot.getItemLevel = GetItemLevel;
	g_draw.unitX = UnitX, g_draw.unitY = UnitY;

	// What each step hides.
	const auto steps = [](Item& item) {  // the first step that hides it, or HIDDEN_LOOT
		LootSettings settings;
		for (settings.hidden = 0; settings.hidden < HIDDEN_LOOT; ++settings.hidden)
			if (IsHidden(settings, Read(item))) break;
		return settings.hidden;
	};
	CHECK(steps(Add("cap ", { TYPE_ARMOR }, QUALITY_INFERIOR)) == HIDE_JUNK);
	CHECK(steps(Add("cap ", { TYPE_ARMOR })) == HIDE_PLAIN);
	CHECK(steps(Add("cap ", { TYPE_ARMOR }, SUPERIOR)) == HIDE_PLAIN);
	CHECK(steps(Add("cap ", { TYPE_ARMOR }, MAGIC)) == HIDE_MAGIC);
	for (const uint32_t quality : { SET, RARE, UNIQUE, CRAFTED }) CHECK(steps(Add("cap ", { TYPE_ARMOR }, quality)) == HIDDEN_LOOT);
	CHECK(steps(Add("cap ", { TYPE_ARMOR }, NORMAL, FLAG_SOCKETED, { { STAT_SOCKETS, 2 } })) == HIDDEN_LOOT);
	CHECK(steps(Add("7pa ", { TYPE_WEAPON }, NORMAL, FLAG_ETHEREAL)) == HIDDEN_LOOT);
	CHECK(steps(Add("rin ", { TYPE_RING }, MAGIC)) == HIDDEN_LOOT);
	CHECK(steps(Add("cm1 ", { TYPE_CHARM }, MAGIC)) == HIDDEN_LOOT);
	CHECK(steps(Add("r01 ", { TYPE_RUNE })) == HIDDEN_LOOT);
	CHECK(steps(Add("gcv ", { TYPE_GEM })) == HIDDEN_LOOT);
	CHECK(steps(Add("hp5 ", { TYPE_LIFE_POTION })) == HIDDEN_LOOT);
	CHECK(steps(Add("vps ", { TYPE_STAMINA_POTION })) == HIDE_JUNK);
	CHECK(steps(Add("gpl ", { TYPE_WEAPON, TYPE_THROWN_POTION })) == HIDE_JUNK);
	CHECK(steps(Add("tsc ", { TYPE_SCROLL })) == HIDE_PLAIN);
	CHECK(steps(Add("key ", { TYPE_KEY })) == HIDE_PLAIN);
	CHECK(steps(Add("leg ", { TYPE_WEAPON, TYPE_QUEST })) == HIDDEN_LOOT);  // Wirt's leg
	g_row[ROW_QUEST_FIELD] = 1;
	CHECK(steps(Add("vip ", { TYPE_ARMOR })) == HIDDEN_LOOT);
	CHECK(GoodOf({}, Read(Add("vip ", { TYPE_AMULET }, UNIQUE))) == Loot::No);
	g_row[ROW_QUEST_FIELD] = 0;

	LootSettings settings;
	auto&        gold = Add("gld ", { TYPE_GOLD }, NORMAL, 0, { { STAT_GOLD, 99 } });
	CHECK(!IsHidden(settings, Read(gold)));
	settings.gold = 100;
	CHECK(IsHidden(settings, Read(gold)));

	// The names.
	const auto name = [&](Item& item, const wchar_t* text) { return StyleName(settings, Read(item), text); };
	auto&      rune = Add("r08 ", { TYPE_RUNE });
	auto&      low  = Add("r07 ", { TYPE_RUNE });
	CHECK(Read(rune).rune == 8 && GoodOf(settings, Read(rune)) == Loot::Rune && GoodOf(settings, Read(low)) == Loot::No);
	CHECK(name(rune, L"\u00FFc8Ral Rune") == L"\u00FFc8*** Ral Rune (8) ***");
	CHECK(name(low, L"Tal Rune") == L"\u00FFc8Tal Rune (7)");
	CHECK(name(Add("hp1 ", { TYPE_LIFE_POTION }), L"\u00FFc0Minor Healing Potion") == L"\u00FFc1Minor Healing Potion");
	auto& base = Add("7pa ", { TYPE_WEAPON }, NORMAL, FLAG_SOCKETED | FLAG_ETHEREAL, { { STAT_SOCKETS, 4 } });
	CHECK(name(base, L"\u00FFc5Thresher") == L"\u00FFc5Thresher [ethereal, 4 sockets]");
	settings.levels = true;
	CHECK(name(base, L"\u00FFc5Thresher") == L"\u00FFc5Thresher [ethereal, 4 sockets, level 85]");
	settings.details = settings.levels = settings.colors = false;
	CHECK(name(base, L"\u00FFc5Thresher") == L"\u00FFc5Thresher" && name(rune, L"\u00FFc8Ral Rune") == L"\u00FFc8Ral Rune (8)");

	// The messages and the marks.
	g_items.clear();
	g_player.unit.inventory = &g_inventory;
	g_room.neighbors = g_rooms, g_room.neighborCount = 1;
	LootWatch  watch;
	const auto update = [&] {
		PlaceOnGround();
		return watch.Update(settings, g_api, g_game, g_loot, g_draw, &g_player.unit, &g_room, 2).size();
	};
	static int  lines = 0;
	const auto  marks = [&](uint32_t level = 2) {
		static int  on = 1, scale = 1, x = 0, y = 0, width = 800, height = 600;
		static RECT area { 0, 0, 800, 600 };
		g_draw.automapOn = &on, g_draw.automapScale = &scale, g_draw.automapX = &x, g_draw.automapY = &y, g_draw.automapArea = &area;
		g_draw.screenWidth = &width, g_draw.screenHeight = &height;
		g_draw.line = [](int, int, int, int, int, int) __stdcall { ++lines; };
		lines = 0;
		watch.DrawMarks(g_draw, level);
		return lines / 4;
	};
	auto& unique = Add("cap ", { TYPE_ARMOR }, UNIQUE);
	auto& own    = Add("cap ", { TYPE_ARMOR }, UNIQUE);
	Add("cap ", { TYPE_ARMOR }, RARE);
	unique.x = 100, unique.y = 100, own.x = 200, own.y = 100;
	unique.unit.mode = ITEM_FALLING;
	own.carried      = true;
	CHECK(update() == 1 && update() == 0 && marks() == 1 && marks(3) == 0);
	own.carried = false;  // the player drops it: a mark, without a message
	CHECK(update() == 0 && marks() == 2);
	unique.carried = true;
	CHECK(update() == 0 && marks() == 1);
	g_items.erase(g_items.begin() + 1);  // the game forgot it, far away
	g_player.x = 2000;
	CHECK(update() == 0 && marks() == 1);
	g_player.x = 200;  // it is not there anymore
	CHECK(update() == 0 && marks() == 0);

	printf(g_failures ? "%d checks failed\n" : "loot: all checks passed\n", g_failures);
	return g_failures != 0;
}
