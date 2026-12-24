#pragma once
// A menu over the game, with one tab for each group of settings. It works with the mouse and with the keyboard.
// It knows nothing about the settings: each row brings the functions that read and change its value.
#include "map_icons.h"

#include <functional>
#include <string>
#include <vector>

namespace target_finder {

struct MenuRow {
	enum Kind { Switch, Value, Button, Note };
	Kind                          kind;
	std::wstring                  label;
	std::function<void(int)>      change;    // direction -1 or 1; a switch and a button always get 1
	std::function<bool()>         isOn;      // only for a switch
	std::function<std::wstring()> value;     // only for a value
	std::function<bool()>         isActive;  // a row that has no effect now is gray; empty is always active
};

struct MenuTab {
	std::wstring         title;
	const char* const*   icon;  // with TAB_ICON rows, or null
	std::vector<MenuRow> rows;
};

class Menu {
public:
	std::vector<MenuTab> tabs;

	auto IsOpen() const -> bool { return m_open; }
	void Toggle() { m_open = !m_open; }
	void Close() { m_open = false; }

	auto Contains(const d2::DrawApi& draw, Point point) const -> bool {
		const auto place = PlaceOf(draw);
		return m_open && point.x >= place.x && point.x < place.x + WIDTH && point.y >= place.y && point.y < place.y + Height();
	}

	// The left button at a point of the screen.
	void Click(const d2::DrawApi& draw, Point point) {
		if (!Contains(draw, point)) return;
		const auto place = PlaceOf(draw);
		const int  x = point.x - place.x, y = point.y - place.y;
		if (y < TITLE) {
			if (x >= WIDTH - TITLE) Close();
			return;
		}
		if (y < ROWS_TOP) {
			if (x < TabWidth() * static_cast<int>(tabs.size())) OpenTab(x / TabWidth());
			return;
		}
		const int index = RowAt(y);
		if (index < 0) return;
		m_row     = index;
		auto& row = Rows()[index];
		if (row.kind != MenuRow::Value) return row.change(1);
		if (x >= VALUE_LEFT && x < VALUE_LEFT + BUTTON) row.change(-1);
		else if (x >= VALUE_RIGHT - BUTTON && x < VALUE_RIGHT) row.change(1);
	}

	// Returns false for a key that the menu does not use.
	auto Press(int key) -> bool {
		if (!m_open) return false;
		const int  count  = static_cast<int>(tabs.size());
		const auto change = [&](int direction) {
			auto& row = Rows()[m_row];
			if (row.kind == MenuRow::Value) row.change(direction);
			else if (row.kind == MenuRow::Switch && row.isOn() != (direction > 0)) row.change(1);
		};
		switch (key) {
		case VK_ESCAPE: Close(); return true;
		case VK_TAB: OpenTab((m_tab + (GetKeyState(VK_SHIFT) < 0 ? count - 1 : 1)) % count); return true;
		case VK_UP: Move(-1); return true;
		case VK_DOWN: Move(1); return true;
		case VK_LEFT: change(-1); return true;
		case VK_RIGHT: change(1); return true;
		case VK_RETURN:
		case VK_SPACE:
			if (Rows()[m_row].kind != MenuRow::Note) Rows()[m_row].change(1);
			return true;
		default: return false;
		}
	}

	// `box` darkens a rectangle.
	void Draw(const d2::DrawApi& draw, decltype(d2::HintApi::box) box, Point mouse) {
		if (!m_open) return;
		const auto place = PlaceOf(draw);
		if (mouse.x != m_mouse.x || mouse.y != m_mouse.y) {  // the keyboard selects a row until the mouse moves again
			m_mouse = mouse;
			if (const int index = Contains(draw, mouse) ? RowAt(mouse.y - place.y) : -1; index >= 0) m_row = index;
		}
		const int  left = place.x, top = place.y, right = left + WIDTH - 1, bottom = top + Height() - 1;
		const auto text = [&](const std::wstring& words, int x, int y, int color) { draw.text(words.c_str(), x, y, color, 0); };
		const auto centered = [&](const std::wstring& words, int from, int to, int y, int color) { text(words, (from + to - draw.textWidth(words.c_str())) / 2, y, color); };
		const auto isOver = [&](int x1, int y1, int x2, int y2) { return mouse.x >= x1 && mouse.x < x2 && mouse.y >= y1 && mouse.y < y2; };

		const int font = draw.setFont(MENU_FONT);
		for (int i = 0; i < 2; ++i) box(left, top, right, bottom, 0, 1);  // each time hides half of what is behind
		Frame(draw, left, top, right, bottom, GOLD);
		Frame(draw, left + 2, top + 2, right - 2, bottom - 2, OUTLINE);

		centered(L"Target Finder", left, right, top + 18, TEXT_GOLD);
		centered(L"X", right - TITLE, right, top + 18, isOver(right - TITLE, top, right, top + TITLE) ? TEXT_WHITE : TEXT_GOLD);

		const int tabsTop = top + TITLE, tabsBottom = tabsTop + TAB_HEIGHT;
		for (int i = 0; i < static_cast<int>(tabs.size()); ++i) {
			const int x1 = left + i * TabWidth(), x2 = x1 + TabWidth();
			const bool over = isOver(x1, tabsTop, x2, tabsBottom);
			centered(tabs[i].title, x1, x2, tabsBottom - 6, i == m_tab ? TEXT_GOLD : over ? TEXT_WHITE : TEXT_GRAY);
			const int color = i == m_tab ? GOLD : over ? BORDER : GRAY, shade = i == m_tab ? 78 : over ? 217 : 200;
			if (tabs[i].icon) DrawIcon(draw, { tabs[i].icon, TAB_ICON, color, shade }, (x1 + x2 - TAB_ICON) / 2, tabsTop);
			if (i == m_tab) {
				for (int line = 0; line < 2; ++line) draw.line(x1 + 8, tabsBottom - 2 + line, x2 - 8, tabsBottom - 2 + line, GOLD, 0xFF);
			}
		}
		draw.line(left + 8, tabsBottom, right - 8, tabsBottom, OUTLINE, 0xFF);

		for (int i = 0; i < static_cast<int>(Rows().size()); ++i) {
			const auto& row      = Rows()[i];
			const int   rowTop   = top + ROWS_TOP + i * ROW, baseline = rowTop + 15;
			const bool  active   = !row.isActive || row.isActive();
			const bool  selected = i == m_row && row.kind != MenuRow::Note;
			const int   color    = row.kind == MenuRow::Note || !active ? TEXT_GRAY : selected ? TEXT_GOLD : TEXT_WHITE;
			if (selected) Fill(draw, left + 7, rowTop + 4, left + 9, rowTop + ROW - 4, GOLD);
			switch (row.kind) {
			case MenuRow::Switch: {
				const int x = left + LABEL_LEFT, y = rowTop + 4;
				Frame(draw, x, y, x + 12, y + 12, selected ? GOLD : BORDER);
				if (row.isOn()) Fill(draw, x + 3, y + 3, x + 9, y + 9, active ? GREEN : BORDER);
				text(row.label, x + 20, baseline, color);
				break;
			}
			case MenuRow::Value: {
				text(row.label, left + LABEL_LEFT + 20, baseline, color);
				const int x1 = left + VALUE_LEFT, x2 = left + VALUE_RIGHT;
				for (const auto& [x, plus] : { std::pair { x1, false }, std::pair { x2 - BUTTON, true } }) {
					const int line = isOver(x, rowTop, x + BUTTON, rowTop + ROW) ? GOLD : BORDER, middle = x + BUTTON / 2, y = rowTop + ROW / 2;
					Frame(draw, x, y - 7, x + BUTTON - 1, y + 7, line);
					draw.line(middle - 3, y, middle + 3, y, line, 0xFF);
					if (plus) draw.line(middle, y - 3, middle, y + 3, line, 0xFF);
				}
				centered(row.value(), x1 + BUTTON, x2 - BUTTON, baseline, color);
				break;
			}
			case MenuRow::Button: {
				const int width = draw.textWidth(row.label.c_str()) + 20, x = left + LABEL_LEFT;
				Frame(draw, x, rowTop + 1, x + width, rowTop + ROW - 2, selected ? GOLD : BORDER);
				text(row.label, x + 10, baseline, color);
				break;
			}
			case MenuRow::Note: text(row.value ? row.value() : row.label, left + LABEL_LEFT + 20, baseline, color); break;
			}
		}
		draw.setFont(font);
	}

private:
	static constexpr int WIDTH = 500, TITLE = 26, TAB_HEIGHT = 40, ROWS_TOP = TITLE + TAB_HEIGHT + 8, ROW = 21, MARGIN = 10;
	static constexpr int LABEL_LEFT = 16, VALUE_LEFT = 362, VALUE_RIGHT = 488, BUTTON = 17;
	static constexpr int GOLD = 108, GREEN = 132, BORDER = 32, GRAY = 214;
	static constexpr int MENU_FONT = 1;  // the one of the messages of the game
	static constexpr int TEXT_GRAY = 5;

	bool  m_open = false;
	int   m_tab = 0, m_row = 0;
	Point m_mouse { -1, -1 };

	auto Rows() -> std::vector<MenuRow>& { return tabs[m_tab].rows; }
	auto TabWidth() const -> int { return WIDTH / static_cast<int>(tabs.size()); }

	// The same for every tab, so that the menu does not jump.
	auto Height() const -> int {
		size_t most = 0;
		for (const auto& tab : tabs) most = std::max(most, tab.rows.size());
		return ROWS_TOP + static_cast<int>(most) * ROW + MARGIN;
	}

	auto PlaceOf(const d2::DrawApi& draw) const -> Point {
		constexpr int GAME_BAR = 47;
		return { (*draw.screenWidth - WIDTH) / 2, std::max(0, (*draw.screenHeight - GAME_BAR - Height()) / 2) };
	}

	// Returns -1 where there is no row that can be selected.
	auto RowAt(int y) -> int {
		const int index = y < ROWS_TOP ? -1 : (y - ROWS_TOP) / ROW;
		return index >= 0 && index < static_cast<int>(Rows().size()) && Rows()[index].kind != MenuRow::Note ? index : -1;
	}

	void OpenTab(int tab) {
		m_tab = tab;
		m_row = 0;
		if (Rows()[0].kind == MenuRow::Note) Move(1);
	}

	void Move(int direction) {
		const int count = static_cast<int>(Rows().size());
		for (int i = 0; i < count; ++i) {
			m_row = (m_row + direction + count) % count;
			if (Rows()[m_row].kind != MenuRow::Note) return;
		}
	}

	static void Frame(const d2::DrawApi& draw, int left, int top, int right, int bottom, int color) {
		draw.line(left, top, right, top, color, 0xFF);
		draw.line(left, bottom, right, bottom, color, 0xFF);
		draw.line(left, top, left, bottom, color, 0xFF);
		draw.line(right, top, right, bottom, color, 0xFF);
	}

	static void Fill(const d2::DrawApi& draw, int left, int top, int right, int bottom, int color) {
		for (int y = top; y <= bottom; ++y) draw.line(left, y, right, y, color, 0xFF);
	}
};

}
