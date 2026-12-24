// Tests the shortcuts with a fake game.
#include "../src/shortcuts.h"

#include <array>
#include <algorithm>
#include <cstdio>
#include <map>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static int     g_lastSlot = 3, g_isLeft[16] {}, g_leftHeld = 1, g_rightHeld = 0, g_released = 0, g_waiting = 0, g_button = 0, g_panels = 0, g_chat = 0;
static int     g_mouseX = 400, g_mouseY = 300, g_width = 800, g_height = 600;
static bool    g_hasSkill = true;
static GameKey g_keys[KEY_COUNT];

// The skill of each slot has the id 100 + slot. The one of the right button is 50 at first, from the item 7.
static SkillRow  g_rows[16];
static Skill     g_skills[16];
static SkillRow  g_ownRow { 50, 0, 0 };
static Skill     g_own { &g_ownRow, nullptr, {}, 7 };
static SkillList g_list { {}, nullptr, &g_own };
static Unit      g_player;

static std::vector<int> g_clicks;
static int              g_given = 0;
static void __fastcall SelectSkill(int slot) {
	if (!g_hasSkill) return;
	g_lastSlot = slot;
	(g_isLeft[slot] ? g_list.left : g_list.right) = &g_skills[slot];
}
static auto __fastcall ClickWorld(int action, int x, int y, int keys) -> int {
	CHECK(x == g_mouseX && y == g_mouseY && keys == (action == 3 ? 8 : 0));
	g_clicks.push_back(action == 3 ? g_list.right->row->id : -1);  // the skill that it uses, or -1 when the key goes up
	return action == 3;
}
static void __stdcall SetRightSkill(Unit* player, int id, int item) {
	CHECK(player == &g_player && id == 50 && item == 7);
	g_list.right = &g_own;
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
	for (int i = 0; i < 16; ++i) g_rows[i].id = static_cast<uint16_t>(100 + i), g_skills[i] = { &g_rows[i], nullptr, {}, -1 };
	g_player.skills = &g_list;
	const auto send = [](uint32_t command, uint32_t id, uint32_t item) __fastcall {
		CHECK(command == 0x3C && id == 50 && item == 7);
		++g_given;
	};
	SkillApi game { SelectSkill, ClickWorld, [] __stdcall { return 8; }, SetRightSkill, send, &g_lastSlot, g_isLeft, &g_leftHeld, &g_rightHeld, &g_released, &g_waiting, &g_button, &g_panels,
		&g_chat, g_keys };
	DrawApi  draw {};
	draw.mouseX = &g_mouseX, draw.mouseY = &g_mouseY, draw.screenWidth = &g_width, draw.screenHeight = &g_height;
	QuickCast        cast;
	uint32_t         now = 1000;
	std::vector<int> held;
	const auto       press   = [&](int slot, int code, bool inTown = false, bool canCast = true) { cast.OnSkillKey(game, draw, &g_player, slot, code, inTown, canCast, now); };
	const auto       wait    = [&](uint32_t time, uint32_t mode) {
		now += time, g_player.mode = mode;
		cast.Update(game, draw, &g_player, [&](int code) { return std::find(held.begin(), held.end(), code) != held.end(); }, now);
	};
	const auto clicked = [&](std::vector<int> wanted) { return std::exchange(g_clicks, {}) == wanted; };
	const auto isOwn   = [] { return g_list.right == &g_own; };
	constexpr uint32_t CASTS = 10;

	// The key uses its skill once until it goes up. Then the button gets its own skill back, after the movement.
	held = { VK_F1 };
	press(5, VK_F1);
	CHECK(clicked({ 105 }) && g_rightHeld == 1 && g_leftHeld == 0);
	press(5, VK_F1);
	wait(500, CASTS);
	CHECK(clicked({}) && g_rightHeld == 1 && !isOwn());
	held = {};
	wait(20, CASTS);
	CHECK(clicked({ -1 }) && g_rightHeld == 0 && g_released == 1);
	wait(20, PLAYER_NEUTRAL);
	CHECK(!isOwn());  // the movement may not have started
	wait(200, CASTS);
	CHECK(!isOwn() && g_given == 0);
	wait(40, PLAYER_NEUTRAL);
	CHECK(isOwn() && g_given == 1 && clicked({}));

	// A second key takes over, and the button gets the first skill back.
	held = { VK_F1, VK_F2 };
	press(1, VK_F1);
	press(2, VK_F2);
	CHECK(clicked({ 101, -1, 102 }));
	held = {};
	wait(10, CASTS);
	wait(200, PLAYER_RUNS);  // maybe to the target
	CHECK(!isOwn());
	held = { VK_LBUTTON };
	wait(10, PLAYER_RUNS);
	CHECK(isOwn() && g_given == 2 && clicked({ -1 }));

	// The right button of the mouse has its own skill at once.
	held = {};
	press(1, VK_F1);
	wait(10, CASTS);
	held = { VK_RBUTTON };
	wait(10, CASTS);
	CHECK(isOwn() && clicked({ 101, -1 }));
	held = {};

	// A skill of the left button works too, and the left button does not change.
	g_isLeft[4] = 1;
	press(4, VK_F1);
	CHECK(clicked({ 104 }) && g_isLeft[4] == 1 && g_list.left == nullptr);
	cast.Forget(game);
	CHECK(g_rightHeld == 0 && clicked({}));
	g_list.right = &g_own;

	// These change nothing.
	const auto nothing = [&] { return isOwn() && clicked({}); };
	press(6, VK_F1, false, false);
	CHECK(nothing());
	press(6, 0);
	CHECK(nothing());
	press(6, VK_F1, true);  // in town
	CHECK(nothing());
	g_panels = 1, g_mouseX = 500;  // over the inventory
	press(6, VK_F1);
	CHECK(nothing());
	g_mouseX = 300, g_mouseY = 580;  // over the bar
	press(6, VK_F1);
	CHECK(nothing());
	g_mouseY = 300, g_hasSkill = false, g_lastSlot = 3;
	press(6, VK_F1);
	CHECK(nothing() && g_lastSlot == 3);
	g_hasSkill = true;

	// Beside the inventory, and in town with a skill that works there.
	g_rows[6].flags = SKILL_IN_TOWN;
	press(6, VK_F1, true);
	CHECK(clicked({ 106 }));
	wait(10, CASTS);
	wait(5000, CASTS);
	CHECK(isOwn() && clicked({ -1 }));

	// An aura stays, and so does a skill that the player chose in the meantime.
	press(1, VK_F1);
	wait(10, CASTS);
	g_list.right = &g_skills[9];
	wait(300, PLAYER_NEUTRAL);
	CHECK(g_list.right == &g_skills[9] && clicked({ 101, -1 }));
	g_rows[8].flags = SKILL_AURA;
	press(8, VK_F1);
	wait(5000, PLAYER_NEUTRAL);
	CHECK(g_list.right == &g_skills[8] && clicked({}));

	// Turned off, it is the original game.
	cast.enabled = false;
	press(2, VK_F1);
	wait(5000, PLAYER_NEUTRAL);
	CHECK(g_list.right == &g_skills[2] && clicked({}));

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
