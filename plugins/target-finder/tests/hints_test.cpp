// Runs the item hints against a small fake game. With a file name as argument, it also saves the drawing.
#include "../src/hints.h"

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
	uint32_t           code = 0, quality = NORMAL, flags = FLAG_IDENTIFIED;
	uint8_t            page = PAGE_BACKPACK, place = 0;
	bool               canWear = true;
	std::vector<int>   types;
	std::map<int, int> stats;
	const wchar_t*     name = L"";
};

static std::vector<std::unique_ptr<Item>> g_items;
static Unit*                              g_worn[13];
static Unit*                              g_cells[40];
static ItemGrid                           g_grids[3];
static Inventory                          g_inventory;
static Unit                               g_player;
static uint8_t                            g_difficulty = 1;
static uint32_t                           g_merchant   = 0;
static uint8_t                            g_row[0x1A8];

static auto Of(Unit* unit) -> Item& { return *reinterpret_cast<Item*>(unit); }
static auto __stdcall GetNextItem(Unit* unit) -> Unit* {
	bool found = unit == nullptr;
	for (auto& item : g_items) {
		if (found) return &item->unit;
		found = &item->unit == unit;
	}
	return nullptr;
}
static auto __stdcall GetFirstItem(Inventory*) -> Unit* { return GetNextItem(nullptr); }
static auto __stdcall GetPage(Unit* unit) -> uint8_t { return Of(unit).page; }
static auto __stdcall GetCode(Unit* unit) -> uint32_t { return Of(unit).code; }
static auto __stdcall GetStat(Unit* unit, int stat, int layer) -> int {
	CHECK(layer == (stat == STAT_CLASS_SKILLS ? 1 : 0));
	const auto found = Of(unit).stats.find(stat);
	return found == Of(unit).stats.end() ? 0 : found->second;
}
static auto __stdcall GetWornItem(Inventory*, int place) -> Unit* { return g_worn[place]; }
static auto __stdcall GetQuality(Unit* unit) -> uint32_t { return Of(unit).quality; }
static auto __stdcall GetFlags(Unit* unit, uint32_t mask, int, const char*) -> uint32_t { return Of(unit).flags & mask; }
static auto __stdcall GetType(Unit* unit) -> uint32_t { return static_cast<uint32_t>(Of(unit).types[0]); }
static auto __stdcall IsType(Unit* unit, int type) -> int {
	const auto& types = Of(unit).types;
	return std::find(types.begin(), types.end(), type) != types.end();
}
static auto __stdcall GetItemRow(uint32_t) -> const uint8_t* { return g_row; }
static void __stdcall GetBodyPlaces(Unit* unit, uint8_t* first, uint8_t* second) { *first = *second = Of(unit).place; }
static auto __stdcall CanWear(Unit* unit, Unit* player, int, int*, int*, int*) -> int {
	CHECK(player == &g_player);
	return Of(unit).canWear;
}
static auto __stdcall GetPrice(Unit*, Unit*, int difficulty, const QuestLog* quests, uint32_t merchant, int kind) -> int {
	CHECK(difficulty == g_difficulty && quests && quests->flags && kind == SELL);
	g_merchant = merchant;
	return 1250;
}
static void __fastcall GetName(Unit* unit, wchar_t* text, int size) { wcsncpy(text, Of(unit).name, static_cast<size_t>(size)); }

static int                  g_width = 640, g_height = 480;
static std::vector<uint8_t> g_image(640 * 480);
static std::vector<std::pair<std::wstring, POINT>> g_texts;
static void __stdcall DrawBox(int x1, int y1, int x2, int y2, int color, int) {
	CHECK(x1 >= 0 && y1 >= 0 && x2 < g_width / 2 && y2 < g_height - 118 && x1 < x2 && y1 < y2);
	for (int y = y1; y < y2; ++y) memset(&g_image[y * g_width + x1], color, x2 - x1);
}
static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int) {
	CHECK(x1 <= x2 && y1 <= y2 && x1 >= 339 && x2 < 339 + 290 && y1 >= 255 && y2 < 255 + 116);
	for (int y = y1; y <= y2; ++y)
		for (int x = x1; x <= x2; ++x) g_image[y * g_width + x] = static_cast<uint8_t>(color);
}
static void __fastcall DrawLabel(const wchar_t* text, int x, int y, int, int) { g_texts.push_back({ text, { x, y } }); }
static auto __fastcall SetFont(int) -> int { return 1; }
static auto __fastcall TextWidth(const wchar_t* text) -> int { return 7 * static_cast<int>(wcslen(text)); }

static auto MakeItems() -> ItemApi {
	ItemApi api {};
	api.getFirstItem = GetFirstItem;
	api.getNextItem  = GetNextItem;
	api.getPage      = GetPage;
	api.getCode      = GetCode;
	api.getStat      = GetStat;
	api.getWornItem  = GetWornItem;
	return api;
}
static const ItemApi ITEMS = MakeItems();
static const GridLayout BACKPACK { 10, 4, 0, 339, 626, 255, 368, 29, 29 };
static const HintApi    GAME { GetQuality, GetFlags, GetType, IsType, GetItemRow, GetBodyPlaces, CanWear, GetPrice, GetName, DrawBox, &g_difficulty, &BACKPACK };

static void Reset() {
	g_items.clear();
	std::fill(std::begin(g_worn), std::end(g_worn), nullptr);
	std::fill(std::begin(g_cells), std::end(g_cells), nullptr);
	g_grids[BACKPACK_GRID] = { {}, 10, 4, g_cells };
	g_inventory.grids      = g_grids;
	g_inventory.gridCount  = 3;
	g_player.inventory     = &g_inventory;
	g_player.row           = 1;  // a sorceress
}
static auto Add(const char (&code)[5], const wchar_t* name, std::vector<int> types, uint32_t quality = NORMAL, std::map<int, int> stats = {}) -> Item& {
	auto& item     = *g_items.emplace_back(std::make_unique<Item>());
	item.unit.type = UNIT_ITEM;
	item.unit.id   = static_cast<uint32_t>(g_items.size());
	item.code      = ItemCode(code);
	item.name      = name;
	item.types     = std::move(types);
	item.quality   = quality;
	item.stats     = std::move(stats);
	*std::find(std::begin(g_cells), std::end(g_cells), nullptr) = &item.unit;
	return item;
}
static void Store(Item& item, uint8_t page) {
	std::replace(std::begin(g_cells), std::end(g_cells), &item.unit, static_cast<Unit*>(nullptr));
	item.page = page;
}
static void Wear(Item& item, int place) {
	Store(item, 0xFF);
	item.unit.mode = 1;
	item.place     = static_cast<uint8_t>(place);
	g_worn[place]  = &item.unit;
}

static std::vector<Hint> g_hints;
static void Read(uint32_t level = 1) { g_hints = ReadHints(ITEMS, GAME, &g_player, level); }
static auto Has(Hint::Group group, const wchar_t* text, size_t places = 1) -> bool {
	for (const auto& hint : g_hints)
		if (hint.group == group && hint.text == text && hint.places.size() == places) return true;
	return false;
}

static void TestCube() {
	Reset();
	Add("gcr ", L"Chipped Ruby", { TYPE_GEM }), Add("gcr ", L"Chipped Ruby", { TYPE_GEM });
	Add("gpv ", L"Perfect Amethyst", { TYPE_GEM }), Add("r01 ", L"El Rune", { TYPE_RUNE }), Add("r12 ", L"Io Rune", { TYPE_RUNE });
	Add("rvs ", L"Rejuvenation Potion", { 78 }), Add("hp1 ", L"Minor Healing Potion", { 76 }), Add("tbk ", L"Tome", { 18 });
	Add("leg ", L"Wirt's Leg", { 29, TYPE_WEAPON, TYPE_QUEST });
	Read();
	CHECK(g_hints.size() == 4);
	CHECK(Has(Hint::Keep, L"Chipped Ruby: 1 more for Flawed Ruby", 2) && Has(Hint::Keep, L"Perfect Amethyst: perfect gem"));
	CHECK(Has(Hint::Keep, L"El Rune: 2 more for Eld") && Has(Hint::Keep, L"Io Rune: rune"));
	Store(Add("gcr ", L"Chipped Ruby", { TYPE_GEM }), PAGE_STASH);
	Read();
	CHECK(Has(Hint::Cube, L"Chipped Ruby: 3 make 1 Flawed Ruby (needs the cube)", 2));
	Store(Add("box ", L"Horadric Cube", { TYPE_QUEST }), PAGE_STASH);
	Read();
	CHECK(Has(Hint::Cube, L"Chipped Ruby: 3 make 1 Flawed Ruby", 2) && g_hints[0].group == Hint::Cube);
	for (const auto& recipe : GetRecipes()) CHECK(recipe.count == 3 && recipe.result);
	CHECK(GetRecipes().size() == 1 + 28 + 9 && GetRecipes().back().item == ItemCode("r09 "));
}

static void TestKeepAndSell() {
	Reset();
	Add("cap ", L"\xFF" L"c4Biggin's Bonnet\nCap", { 37, TYPE_ARMOR }, UNIQUE).canWear = false;
	Add("cap ", L"Cap", { 37, TYPE_ARMOR }).canWear                                    = false;
	Add("crs ", L"Crystal Sword", { 30, TYPE_WEAPON }, SUPERIOR, { { STAT_SOCKETS, 4 } });
	Add("rin ", L"Ring", { TYPE_RING }, MAGIC).flags = 0;
	Add("amu ", L"Rare Amulet", { TYPE_AMULET }, RARE, { { 127, 1 }, { 39, 30 }, { 7, 20 << 8 } }).canWear = false;
	Add("amu ", L"Weak Amulet", { TYPE_AMULET }, MAGIC, { { 9, 5 << 8 } }).canWear                        = false;
	Add("cm1 ", L"Small Charm", { 82, TYPE_CHARM }, MAGIC);
	Read(103);
	CHECK(g_hints.size() == 7 && g_merchant == 257);
	CHECK(Has(Hint::Keep, L"Biggin's Bonnet Cap: unique") && Has(Hint::Sell, L"Cap: 1250 gold") && Has(Hint::Keep, L"Crystal Sword: 4 sockets"));
	CHECK(Has(Hint::Identify, L"Ring: identify it first") && Has(Hint::Keep, L"Small Charm: charm"));
	CHECK(Has(Hint::Keep, L"Rare Amulet: +1 all skills, +30 fire resist, +20 life") && Has(Hint::Sell, L"Weak Amulet: 1250 gold; +5 mana"));
}

static void TestWear() {
	Reset();
	Wear(Add("cap ", L"Cap", { 37, TYPE_ARMOR }, MAGIC, { { STAT_DEFENSE, 20 }, { 39, 10 } }), 1);
	Wear(Add("sst ", L"Staff", { 26, TYPE_WEAPON }, MAGIC, { { STAT_TWO_HANDED_MIN_DAMAGE, 1 }, { STAT_TWO_HANDED_MIN_DAMAGE + 1, 5 } }), 4);
	Wear(Add("rin ", L"Good Ring", { TYPE_RING }, MAGIC, { { 0, 20 } }), 6);
	Wear(Add("rin ", L"Bad Ring", { TYPE_RING }, MAGIC, { { 0, 2 } }), 7);
	Add("hlm ", L"Helm", { 37, TYPE_ARMOR }, MAGIC, { { STAT_DEFENSE, 30 }, { 41, 12 } }).place = 1;
	Add("skp ", L"Plain Helm", { 37, TYPE_ARMOR }, NORMAL, { { STAT_DEFENSE, 40 } }).place      = 1;  // loses the resistance
	Add("axe ", L"Axe", { 28, TYPE_WEAPON }, NORMAL, { { STAT_MIN_DAMAGE, 40 }, { STAT_MIN_DAMAGE + 1, 60 } }).place = 4;
	Add("lst ", L"Long Staff", { 26, TYPE_WEAPON }, NORMAL, { { STAT_TWO_HANDED_MIN_DAMAGE, 2 }, { STAT_TWO_HANDED_MIN_DAMAGE + 1, 8 } }).place = 4;
	Add("rin ", L"New Ring", { TYPE_RING }, MAGIC, { { 0, 12 } }).place = 6;
	Add("lbt ", L"Boots", { 15, TYPE_ARMOR }).place                     = 9;
	auto& heavy   = Add("fhl ", L"Full Helm", { 37, TYPE_ARMOR }, NORMAL, { { STAT_DEFENSE, 99 }, { 41, 40 } });
	heavy.place   = 1;
	heavy.canWear = false;
	Read();
	CHECK(Has(Hint::Wear, L"Helm: defense 30, now 20; +12 lightning resist, -10 fire resist") == true);
	CHECK(Has(Hint::Sell, L"Plain Helm: 1250 gold") && Has(Hint::Sell, L"Axe: 1250 gold"));
	CHECK(Has(Hint::Wear, L"Long Staff: damage 5, now 3") && Has(Hint::Wear, L"New Ring: +10 strength") && Has(Hint::Wear, L"Boots: nothing worn there"));
	CHECK(Has(Hint::Sell, L"Full Helm: 1250 gold; +40 lightning resist"));
}

static void TestDrawing(const char* file) {
	int     on = 0;
	RECT    area {};
	DrawApi draw {};
	draw.text = DrawLabel, draw.setFont = SetFont, draw.textWidth = TextWidth, draw.line = DrawLine;
	draw.screenWidth = &g_width, draw.screenHeight = &g_height, draw.automapOn = &on, draw.automapArea = &area;
	DrawHints(draw, GAME, g_hints, true);
	CHECK(g_texts.size() > g_hints.size());
	for (const auto& [text, position] : g_texts) CHECK(position.x + TextWidth(text.c_str()) < g_width / 2);
	if (file) {
		if (FILE* out = fopen(file, "wb")) {
			fwrite(g_image.data(), 1, g_image.size(), out);
			fclose(out);
		}
	}
	g_texts.clear();
	DrawHints(draw, GAME, g_hints, false);
	CHECK(g_texts.empty());
	std::vector<Hint> many;
	for (int i = 0; i < 40; ++i) many.push_back({ Hint::Sell, L"A very long name of an item that does not fit in the list " + std::to_wstring(i), {} });
	DrawHints(draw, GAME, many, true);
	CHECK(g_texts.back().first == L"... and more" && g_texts.back().second.y < g_height - 118);
	for (const auto& [text, position] : g_texts) CHECK(position.x + TextWidth(text.c_str()) < g_width / 2);
}

int main(int count, char** arguments) {
	TestCube();
	TestKeepAndSell();
	TestWear();
	TestDrawing(count > 1 ? arguments[1] : nullptr);
	puts(g_failures == 0 ? "hints: all tests passed" : "hints: tests failed");
	return g_failures != 0;
}
