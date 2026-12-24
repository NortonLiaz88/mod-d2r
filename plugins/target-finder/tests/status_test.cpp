// Tests the lines of status with a fake character and a fake area.
#include "../src/status.h"

#include <cstdio>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static int  g_level = 2, g_experience = 1000;
static auto __stdcall GetStat(Unit*, int stat, int) -> int { return stat == STAT_LEVEL ? g_level : stat == STAT_EXPERIENCE ? g_experience : 0; }
static auto __stdcall GetExperience(int character, int level) -> uint32_t {
	CHECK(character == 1);
	constexpr uint32_t TOTALS[] = { 0, 500, 1500, 3750 };
	return level < 4 ? TOTALS[level] : level == 97 ? 3000000000u : 3520485254u;
}
static auto __stdcall GetMaxLevel(int) -> uint32_t { return 99; }

static std::vector<POINT> g_places;
static void __fastcall DrawLabel(const wchar_t*, int x, int y, int, int) { g_places.push_back({ x, y }); }
static auto __fastcall SetFont(int) -> int { return 1; }

int main() {
	CHECK(GroupDigits(0) == L"0" && GroupDigits(999) == L"999" && GroupDigits(1000) == L"1,000" && GroupDigits(3520485254u) == L"3,520,485,254");

	uint8_t        row[0x220] {};
	const uint16_t levels[] = { 2, 36, 68 };
	memcpy(row + LEVEL_NAME_FIELD, L"Cold Plains", sizeof(L"Cold Plains"));
	CHECK(AreaText(row, 0) == L"Cold Plains" && AreaText(nullptr, 0).empty());  // like a town
	memcpy(row + LEVEL_MONSTERS_FIELD, levels, sizeof(levels));
	CHECK(AreaText(row, 0) == L"Cold Plains, area level 2" && AreaText(row, 2) == L"Cold Plains, area level 68" && AreaText(row, 9) == L"Cold Plains, area level 68");

	ItemApi items {};
	items.getStat = GetStat;
	StatusApi game {};
	game.getExperience = GetExperience, game.getMaxLevel = GetMaxLevel;
	Unit player {};
	player.row      = 1;
	const auto text = [&](int level, uint32_t experience) {
		g_level = level, g_experience = static_cast<int>(experience);
		return ExperienceText(game, items, &player);
	};
	CHECK(text(1, 0) == L"Level 1: 0.0%, 500 to go");
	CHECK(text(2, 1000) == L"Level 2: 50.0%, 500 to go");
	CHECK(text(2, 1499) == L"Level 2: 99.9%, 1 to go");
	CHECK(text(98, 3400000000u) == L"Level 98: 76.8%, 120,485,254 to go");  // more than an int holds
	CHECK(text(99, 3520485254u) == L"Level 99" && text(2, 100) == L"Level 2" && text(0, 0) == L"Level 0");

	int     height = 600;
	DrawApi draw {};
	draw.text = DrawLabel, draw.setFont = SetFont, draw.screenHeight = &height;
	DrawStatus(draw, { L"one", L"two" });
	CHECK(g_places.size() == 2 && g_places[1].y == 600 - STATUS_BOTTOM - LINE_HEIGHT && g_places[0].y == g_places[1].y - LINE_HEIGHT);
	DrawStatus(draw, {});
	CHECK(g_places.size() == 2);
	puts(g_failures == 0 ? "status: all tests passed" : "status: tests failed");
	return g_failures;
}
