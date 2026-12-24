// Tests the menu with the mouse and the keyboard, at each size of the screen.
#include "../src/menu.h"

#include <cstdio>
#include <cstring>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

struct Label {
	std::wstring text;
	int          x, y, color;
};
static uint8_t            g_screen[1080][1920];  // 1 is a box, 2 a bright line and 3 a dark one
static bool               g_afterLines = false;
static int                g_boxes = 0;
static int                g_width = 640, g_height = 480, g_lines = 0;
static std::vector<Label> g_labels;

static void __fastcall DrawLabel(const wchar_t* text, int x, int y, int color, int) {
	CHECK(x >= 0 && y >= 14 && x + 7 * static_cast<int>(wcslen(text)) < g_width && y < g_height - 47);
	g_labels.push_back({ text, x, y, color });
}
static auto __fastcall SetFont(int) -> int { return 1; }
static auto __fastcall TextWidth(const wchar_t* text) -> int { return 7 * static_cast<int>(wcslen(text)); }
static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int) {
	for (int y = y1; y <= y2; ++y) memset(&g_screen[y][x1], color == OUTLINE ? 3 : 2, x2 - x1 + 1);
	CHECK(x1 <= x2 && y1 <= y2 && x1 >= 0 && y1 >= 0 && x2 < g_width && y2 < g_height - 47);
	++g_lines;
}
static void __stdcall DrawBox(int x1, int y1, int x2, int y2, int, int) {
	CHECK(x1 >= 0 && y1 >= 0 && x1 < x2 && y1 < y2 && x2 < g_width && y2 < g_height - 47);
	++g_boxes;
	for (int y = y1; y < y2; ++y)
		for (int x = x1; x < x2; ++x) {
			CHECK(!g_afterLines || g_screen[y][x] != 2);  // like D2GL, which draws the boxes last
			g_screen[y][x] = 1;
		}
}

static auto MakeDraw() -> DrawApi {
	DrawApi draw {};
	draw.text = DrawLabel, draw.setFont = SetFont, draw.textWidth = TextWidth, draw.line = DrawLine;
	draw.screenWidth = &g_width, draw.screenHeight = &g_height;
	return draw;
}
static const DrawApi DRAW = MakeDraw();

static Menu g_menu;
static auto Find(const wchar_t* text, Point mouse = { 0, 0 }) -> Label {
	g_labels.clear();
	g_menu.Draw(DRAW, DrawBox, mouse);
	for (const auto& label : g_labels)
		if (label.text == text) return label;
	return { L"", -1, -1, -1 };
}
static void ClickOn(const wchar_t* text, int right = 2) {
	const auto label = Find(text);
	CHECK(label.x >= 0);
	g_menu.Click(DRAW, { label.x + right, label.y - 4 });
}

int main() {
	bool first = false, second = true;
	int  amount = 5, pressed = 0;
	g_menu.tabs = {
		{ L"One", ICON_TAB_MAP,
			{
				{ MenuRow::Switch, L"First", [&](int) { first = !first; }, [&] { return first; }, {}, {} },
				{ MenuRow::Note, L"A note", {}, {}, {}, {} },
				{ MenuRow::Value, L"Amount", [&](int direction) { amount += direction; }, {}, [&] { return std::to_wstring(amount); }, [&] { return first; } },
				{ MenuRow::Button, L"Press", [&](int) { ++pressed; }, {}, {}, {} },
			} },
		{ L"Two", nullptr, std::vector<MenuRow>(11, { MenuRow::Switch, L"Second", [&](int) { second = !second; }, [&] { return second; }, {}, {} }) },
	};
	// Closed, it takes nothing and draws nothing.
	CHECK(!g_menu.Contains(DRAW, { 320, 200 }) && !g_menu.Press(VK_DOWN) && Find(L"First").x < 0 && g_lines == 0);

	for (const auto& [width, height] : { std::pair { 640, 480 }, std::pair { 800, 600 }, std::pair { 1068, 600 }, std::pair { 1920, 1080 } }) {
		g_width = width, g_height = height;
		first = false, second = true, amount = 5, pressed = 0;
		g_menu.Toggle();
		CHECK(g_menu.IsOpen() && g_menu.Contains(DRAW, { width / 2, height / 2 - 24 }) && !g_menu.Contains(DRAW, { 5, 5 }) && !g_menu.Contains(DRAW, { width / 2, height - 20 }));
		ClickOn(L"One");

		// No box covers a bright line, and nothing in the menu is left without a box or a line.
		memset(g_screen, 0, sizeof(g_screen));
		g_boxes = 0;
		const auto corner = Find(L"One");
		CHECK(g_boxes > 0 && g_boxes < 400);
		g_afterLines = true;
		Find(L"One");
		g_afterLines = false;
		for (int y = corner.y - 55; y < corner.y + 100; ++y)
			for (int x = corner.x; x < corner.x + 300; ++x) CHECK(g_screen[y][x] != 0);

		// The mouse.
		CHECK(Find(L"Amount").color == 5);  // gray, because the first one is off
		ClickOn(L"First");
		CHECK(first && Find(L"Amount").color == 0);
		ClickOn(L"A note");
		ClickOn(L"Amount");  // only selects it
		CHECK(first && amount == 5 && Find(L"Amount").color == 4);
		const int left = Find(L"Press").x - 26;  // of the menu
		const int y    = Find(L"Amount").y - 4;
		g_menu.Click(DRAW, { left + 370, y });
		CHECK(amount == 4);
		g_menu.Click(DRAW, { left + 480, y });
		g_menu.Click(DRAW, { left + 480, y });
		g_menu.Click(DRAW, { left + 425, y });  // on the number
		CHECK(amount == 6);
		ClickOn(L"Press");
		CHECK(pressed == 1);
		ClickOn(L"Two");
		CHECK(Find(L"Second").x > 0 && Find(L"First").x < 0);
		ClickOn(L"Second");
		CHECK(!second);
		ClickOn(L"One");
		CHECK(Find(L"Press", { left + 40, Find(L"Press").y - 4 }).color == 4);  // under the mouse

		// The keyboard. It passes over the note.
		ClickOn(L"One");
		CHECK(g_menu.Press(VK_DOWN) && g_menu.Press(VK_RIGHT) && amount == 7 && g_menu.Press(VK_LEFT) && amount == 6);
		CHECK(g_menu.Press(VK_UP) && g_menu.Press(VK_RIGHT) && first && g_menu.Press(VK_LEFT) && !first && g_menu.Press(VK_SPACE) && first);
		CHECK(g_menu.Press(VK_UP) && g_menu.Press(VK_RIGHT) && pressed == 1 && g_menu.Press(VK_RETURN) && pressed == 2);
		CHECK(g_menu.Press(VK_TAB) && Find(L"Second").x > 0 && !g_menu.Press('A') && g_menu.IsOpen());
		CHECK(g_menu.Press(VK_ESCAPE) && !g_menu.IsOpen() && !g_menu.Press(VK_ESCAPE));
		g_menu.Toggle();
		ClickOn(L"X");
		CHECK(!g_menu.IsOpen());
	}
	puts(g_failures == 0 ? "menu: all tests passed" : "menu: tests failed");
	return g_failures;
}
