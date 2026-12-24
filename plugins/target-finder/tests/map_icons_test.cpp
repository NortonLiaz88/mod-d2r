// Tests the icons on the automap with a fake screen.
#include "../src/map_icons.h"

#include <cstdio>
#include <cstring>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

constexpr int WIDTH = 800, HEIGHT = 600;

static uint8_t                   g_screen[HEIGHT][WIDTH];
static std::vector<std::wstring> g_labels;
static int                       g_mouseX = 0, g_mouseY = 0;
static LayerInfo                 g_layers[] = { {}, { {}, 5 }, { {}, 5 }, { {}, 6 } };  // areas 1 and 2 share the automap

static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int) {
	CHECK(y1 == y2 && x1 <= x2 && x1 >= 0 && x2 < WIDTH && y1 >= 0 && y1 < HEIGHT);
	memset(&g_screen[y1][x1], color, x2 - x1 + 1);
}
static void __fastcall DrawLabel(const wchar_t* text, int, int, int, int) { g_labels.push_back(text); }
static auto __fastcall GetLayerInfo(uint32_t level) -> LayerInfo* { return level < std::size(g_layers) ? &g_layers[level] : nullptr; }

int main() {
	static int  on = 1, scale = 10, x = 0, y = 0, width = WIDTH, height = HEIGHT;
	static RECT area { 0, 0, WIDTH, HEIGHT };
	DrawApi     draw {};
	draw.line = DrawLine, draw.text = DrawLabel;
	draw.setFont   = [](int) __fastcall { return 1; };
	draw.textWidth = [](const wchar_t*) __fastcall { return 50; };
	draw.automapOn = &on, draw.automapScale = &scale, draw.automapX = &x, draw.automapY = &y, draw.automapArea = &area;
	draw.screenWidth = &width, draw.screenHeight = &height, draw.mouseX = &g_mouseX, draw.mouseY = &g_mouseY;

	// The rows of each icon have the size of the icon.
	for (const auto& icon : PLACE_ICONS)
		for (int row = 0; row < icon.size; ++row) CHECK(strlen(icon.rows[row]) == static_cast<size_t>(icon.size));
	for (const auto* icon : { ICON_TAB_MAP, ICON_TAB_POTIONS, ICON_TAB_ITEMS, ICON_TAB_LOOT, ICON_TAB_INTERFACE, ICON_TAB_CHRISTMAS, ICON_TAB_KEYS })
		for (int row = 0; row < TAB_ICON; ++row) CHECK(strlen(icon[row]) == static_cast<size_t>(TAB_ICON));

	Api game {};
	game.getLayerInfo = GetLayerInfo;
	// A place in subtiles is at (x - y) * 16 / 10 + 8, (x + y) * 8 / 10 - 8 of the screen.
	const Target waypoint { Target::Waypoint, 300, 100, 0, L"Waypoint" }, exit { Target::Exit, 200, 100, 2, L"Cold Plains" }, otherSide { Target::Exit, 202, 100, 1, L"Blood Moor" };
	MapPlaces    places;
	places.Remember(1, { waypoint, exit });
	places.Remember(2, { otherSide });
	places.Remember(3, { { Target::Chest, 250, 100, 0, L"Special Chest" } });
	CHECK(places.Icons(game, 1).size() == 3 && places.Icons(game, 2).size() == 3 && places.Icons(game, 3).size() == 1 && places.Icons(game, 9).empty());
	CHECK(places.Icons(game, 2)[0].name == L"Blood Moor");  // the current area comes first

	const auto redraw = [&] {
		memset(g_screen, 0, sizeof(g_screen));
		g_labels.clear();
		DrawMapIcons(draw, places.Icons(game, 1));
	};
	const auto hasIcon = [&](Point middle) { return g_screen[middle.y - BADGE_RADIUS + 1][middle.x - 5] != 0; };
	redraw();
	CHECK(hasIcon({ 328, 312 }) && hasIcon({ 168, 232 }) && g_labels.empty());
	CHECK(g_screen[232][168 + 11] == 0);  // the other side of the exit has no second icon

	g_mouseX = 330, g_mouseY = 315;
	redraw();
	CHECK(g_labels.size() == 1 && g_labels[0] == L"Waypoint");

	x = 322;  // too close to the edge of the screen
	redraw();
	CHECK(!hasIcon({ 9, 312 }) && g_labels.empty());
	x = 0, on = 0;
	redraw();
	CHECK(!hasIcon({ 328, 312 }));
	on = 1, places.enabled = false;
	redraw();
	CHECK(!hasIcon({ 328, 312 }));

	printf(g_failures ? "%d checks failed\n" : "map icons: all checks passed\n", g_failures);
	return g_failures != 0;
}
