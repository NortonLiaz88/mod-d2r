// Tests the shortcuts with a fake game.
#include "../src/shortcuts.h"

#include <array>
#include <cstdio>
#include <map>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static int     g_lastSlot = 3, g_isLeft[16] {}, g_leftHeld = 1, g_rightHeld = 0, g_released = 0, g_waiting = 0, g_button = 0, g_panels = 0, g_chat = 0;
static int     g_mouseX = 400, g_mouseY = 300, g_width = 800, g_height = 600, g_selected = -1;
static bool    g_hasSkill = true;
static GameKey g_keys[KEY_COUNT];

static std::vector<int> g_clicks;
static void __fastcall SelectSkill(int slot) {
	g_selected = slot;
	if (g_hasSkill) g_lastSlot = slot;
}
static auto __fastcall ClickWorld(int action, int x, int y, int keys) -> int {
	CHECK(x == g_mouseX && y == g_mouseY && keys == (action == 3 ? 8 : 0));
	CHECK(action == 5 || g_lastSlot == g_selected);  // the skill is selected first
	g_clicks.push_back(action);
	return action == 3;
}

struct Item {
	Unit     unit {};
	uint32_t code = 0;
	int      quantity = 0;
	uint8_t  page = PAGE_BACKPACK;
	bool     busy = false;
};
static std::vector<Item> g_items;
static int               g_life = 100;
static auto Of(Unit* unit) -> Item& { return *reinterpret_cast<Item*>(unit); }
static auto __stdcall GetNextItem(Unit* unit) -> Unit* {
	const size_t next = unit ? static_cast<size_t>(&Of(unit) - g_items.data()) + 1 : 0;
	return next < g_items.size() ? &g_items[next].unit : nullptr;
}
static std::vector<std::array<uint32_t, 4>> g_sent;

int main() {
	SkillApi game { SelectSkill, ClickWorld, [] __stdcall { return 8; }, &g_lastSlot, g_isLeft, &g_leftHeld, &g_rightHeld, &g_released, &g_waiting, &g_button, &g_panels, &g_chat, g_keys };
	DrawApi  draw {};
	draw.mouseX = &g_mouseX, draw.mouseY = &g_mouseY, draw.screenWidth = &g_width, draw.screenHeight = &g_height;
	QuickCast  cast;
	bool       held    = true;
	const auto update  = [&] { cast.Update(game, draw, [&](int code) { return code == VK_F1 && held; }); };
	const auto clicked = [&](std::vector<int> wanted) { return std::exchange(g_clicks, {}) == wanted; };

	// The key selects and uses the skill, once until it goes up.
	cast.OnSkillKey(game, draw, 5, VK_F1, true);
	CHECK(clicked({ 3 }) && g_lastSlot == 5 && g_rightHeld == 1 && g_leftHeld == 0);
	cast.OnSkillKey(game, draw, 5, VK_F1, true);
	update();
	CHECK(clicked({}) && g_rightHeld == 1);
	held = false;
	update();
	CHECK(clicked({ 5 }) && g_rightHeld == 0 && g_released == 1);
	update();
	CHECK(clicked({}));

	// A second key replaces the first one.
	cast.OnSkillKey(game, draw, 1, VK_F1, true);
	cast.OnSkillKey(game, draw, 2, VK_F2, true);
	CHECK(clicked({ 3, 5, 3 }) && g_lastSlot == 2);
	cast.Forget(game);
	CHECK(clicked({}) && g_rightHeld == 0);

	// These only select the skill.
	const auto onlySelects = [&](int slot, int code, bool canCast) {
		cast.OnSkillKey(game, draw, slot, code, canCast);
		return clicked({}) && g_selected == slot;
	};
	CHECK(onlySelects(4, VK_F1, false) && onlySelects(4, 0, true));
	g_isLeft[4] = 1;
	CHECK(onlySelects(4, VK_F1, true));
	g_hasSkill = false, g_lastSlot = 3;
	CHECK(onlySelects(6, VK_F1, true) && g_lastSlot == 3);
	g_hasSkill = true, g_panels = 1, g_mouseX = 500;  // over the inventory
	CHECK(onlySelects(6, VK_F1, true));
	g_mouseX = 300, g_mouseY = 580;  // over the bar
	CHECK(onlySelects(6, VK_F1, true));
	g_mouseY = 300, cast.enabled = false;
	CHECK(onlySelects(6, VK_F1, true));
	cast.enabled = true;
	cast.OnSkillKey(game, draw, 6, VK_F1, true);  // beside the inventory
	CHECK(clicked({ 3 }));

	g_keys[60].code = 'Z';
	CHECK(IsGameKey(game, 'Z') && !IsGameKey(game, 'X'));

	// The items.
	ItemApi items {};
	items.getFirstItem = [](Inventory*) __stdcall { return GetNextItem(nullptr); };
	items.getNextItem  = GetNextItem;
	items.getPage      = [](Unit* unit) __stdcall { return Of(unit).page; };
	items.getCode      = [](Unit* unit) __stdcall { return Of(unit).code; };
	items.getStat      = [](Unit* unit, int stat, int) __stdcall { return stat == STAT_LIFE ? g_life : Of(unit).quantity; };
	items.getMaxLife   = [](Unit*) __stdcall { return 100; };
	items.isBusy       = [](Unit* unit) __fastcall { return static_cast<int>(Of(unit).busy); };
	items.sendUnit     = [](uint32_t command, uint32_t id, uint32_t x, uint32_t y) __fastcall { g_sent.push_back({ command, id, x, y }); };
	Unit       player {};
	const auto add = [](const char (&code)[5], int quantity = 0, uint8_t page = PAGE_BACKPACK) {
		Item item;
		item.unit.type = UNIT_ITEM, item.unit.mode = ITEM_STORED, item.unit.id = static_cast<uint32_t>(g_items.size()) + 1;
		item.code = ItemCode(code), item.quantity = quantity, item.page = page;
		g_items.push_back(item);
	};
	const auto idOf = [](Unit* unit) { return unit ? unit->id : 0; };
	CHECK(!FindPortal(items, &player) && !FindRejuvenation(items, &player));
	add("tsc "), add("tbk ", 0), add("tbk ", 5, PAGE_STASH), add("rvl "), add("rvs "), add("rvs ", 0, PAGE_STASH);
	CHECK(idOf(FindPortal(items, &player)) == 1);
	g_items[1].quantity = 3;
	CHECK(idOf(FindPortal(items, &player)) == 2);
	g_life = 65;
	CHECK(idOf(FindRejuvenation(items, &player)) == 5);
	g_life = 64;
	CHECK(idOf(FindRejuvenation(items, &player)) == 4);
	g_items[3].page = PAGE_CUBE;
	CHECK(idOf(FindRejuvenation(items, &player)) == 5);

	UseFromBackpack(items, &g_items[1].unit, { 70, 80 });
	g_items[0].busy = true;
	UseFromBackpack(items, &g_items[0].unit, { 70, 80 });
	CHECK(g_sent.size() == 1 && g_sent[0] == (std::array<uint32_t, 4> { 0x20, 2, 70, 80 }));

	printf(g_failures ? "%d checks failed\n" : "shortcuts: all checks passed\n", g_failures);
	return g_failures != 0;
}
