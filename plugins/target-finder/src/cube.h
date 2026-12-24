#pragma once
// A larger Horadric Cube. The game reads the size from one of its tables, and the plugin changes that table when the game loads it.
#include "hats.h"
#include "hints.h"

#include <set>
#include <string>

namespace target_finder {

constexpr int CUBE_COLUMNS = 10, CUBE_ROWS = 7;
constexpr int OLD_CUBE_COLUMNS = 3, OLD_CUBE_ROWS = 4;

// Returns false when the table is not the one of the original game.
inline auto EnlargeCube(d2::InventoryRow* rows, int count) -> bool {
	constexpr int SCREENS[] = { 0, 16 };  // the first row for each size of the screen: 640x480 and 800x600
	constexpr int LEFT      = -102;       // to the middle of the panel
	if (!rows) return false;
	for (const int screen : SCREENS) {
		const int index = screen + d2::CUBE_ROW;
		if (index >= count || rows[index].grid.columns != OLD_CUBE_COLUMNS || rows[index].grid.rows != OLD_CUBE_ROWS || rows[index].grid.squareWidth != 29
			|| rows[index].grid.squareHeight != 29)
			return false;
	}
	for (const int screen : SCREENS) {
		auto& grid = rows[screen + d2::CUBE_ROW].grid;
		// The last row stays where it is, over the button of the cube.
		grid.left += LEFT;
		grid.right = grid.left + CUBE_COLUMNS * grid.squareWidth - 1;
		grid.top -= (CUBE_ROWS - OLD_CUBE_ROWS) * grid.squareHeight;
		grid.columns = CUBE_COLUMNS;
		grid.rows    = CUBE_ROWS;
	}
	return true;
}

// True when an item is outside the places of the original cube, where the original game could lose it.
inline auto UsesNewPlaces(const d2::Inventory* inventory) -> bool {
	if (!inventory || !inventory->grids || inventory->gridCount <= d2::CUBE_GRID) return false;
	const auto& grid = inventory->grids[d2::CUBE_GRID];
	if (!grid.items) return false;
	for (int y = 0; y < grid.height; ++y)
		for (int x = 0; x < grid.width; ++x)
			if ((x >= OLD_CUBE_COLUMNS || y >= OLD_CUBE_ROWS) && grid.items[y * grid.width + x]) return true;
	return false;
}

// The gold squares, where the original cube was, are for the ingredients. The other squares only keep things.
// Finds out which items are completely inside of them. The game asks for each item when somebody uses the cube.
class Ingredients {
public:
	// Returns true if there is anything outside, which the original game would count as an ingredient too.
	auto Read(const d2::Inventory* inventory) -> bool {
		m_inside.clear();
		std::set<const d2::Unit*> outside;
		if (!inventory || !inventory->grids || inventory->gridCount <= d2::CUBE_GRID) return false;
		const auto& grid = inventory->grids[d2::CUBE_GRID];
		if (!grid.items) return false;
		for (int y = 0; y < grid.height; ++y)
			for (int x = 0; x < grid.width; ++x)
				if (const auto* item = grid.items[y * grid.width + x]) (x < OLD_CUBE_COLUMNS && y < OLD_CUBE_ROWS ? m_inside : outside).insert(item);
		for (const auto* item : outside) m_inside.erase(item);
		return !outside.empty();
	}
	auto Contains(const d2::Unit* item) const -> bool { return m_inside.contains(item); }

private:
	std::set<const d2::Unit*> m_inside;
};

// The characters with items in the new places, as names with commas between them.
inline auto HasName(const std::wstring& names, const std::wstring& name) -> bool { return (L"," + names + L",").find(L"," + name + L",") != std::wstring::npos; }

inline auto ChangeName(const std::wstring& names, const std::wstring& name, bool wanted) -> std::wstring {
	if (name.empty() || HasName(names, name) == wanted) return names;
	if (wanted) return names.empty() ? name : names + L"," + name;
	auto       all   = L"," + names + L",";
	all.erase(all.find(L"," + name + L","), name.size() + 1);
	return all.size() <= 2 ? L"" : all.substr(1, all.size() - 2);
}

// Copies the files of all characters to a new folder beside them. The path ends with a backslash.
// Returns the folder, or nothing if a file could not be copied.
inline auto BackUpCharacters(const std::wstring& saves, const std::wstring& name) -> std::wstring {
	constexpr int MOST_FOLDERS = 100;
	auto          folder       = saves + name;
	for (int i = 2; !CreateDirectoryW(folder.c_str(), nullptr); ++i) {
		if (GetLastError() != ERROR_ALREADY_EXISTS || i > MOST_FOLDERS) return {};
		folder = saves + name + L"-" + std::to_wstring(i);
	}
	WIN32_FIND_DATAW file;
	const auto       search = FindFirstFileW((saves + L"*").c_str(), &file);
	if (search == INVALID_HANDLE_VALUE) return {};
	int  characters = 0;
	bool copied     = true;
	do {
		if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		const std::wstring found = file.cFileName;
		copied                   = CopyFileW((saves + found).c_str(), (folder + L"\\" + found).c_str(), TRUE);
		characters += found.size() > 4 && _wcsicmp(found.c_str() + found.size() - 4, L".d2s") == 0;
	} while (copied && FindNextFileW(search, &file));
	copied = copied && GetLastError() == ERROR_NO_MORE_FILES;
	FindClose(search);
	return copied && characters > 0 ? folder : L"";
}

// The game keeps a character in a file of at most 8192 bytes. With more, it stops saving and says nothing.
class SaveSize {
public:
	static constexpr int MOST = 8192, WARNING = 7400;

	// The size and the time of the file, and about how many bytes the items need now.
	auto Update(int fileSize, int64_t fileTime, int items) -> int {
		if (fileTime != m_time) {
			m_time = fileTime;
			m_rest = fileSize - items;
		}
		return m_rest + items;
	}
	void Forget() { m_time = 0; }

	static auto Measure(const d2::ItemApi& game, const d2::HintApi& items, d2::Inventory* inventory) -> int {
		constexpr int SIMPLE = 14, OTHER = 45;  // bytes; gems, runes and potions are simple
		int           size   = 0;
		for (auto* item = game.getFirstItem(inventory); item; item = game.getNextItem(item)) size += items.getFlags(item, 0xFFFFFFFF, 0, "") & d2::ITEM_SIMPLE ? SIMPLE : OTHER;
		return size;
	}

private:
	int64_t m_time = 0;
	int     m_rest = 0;  // of the file, without the items
};

// The part of the panel behind the squares: a frame of stone and dark squares, drawn from nothing.
class CubePanel {
public:
	static constexpr int FRAME = 6, SQUARE = 29, PARTS = 2;
	static constexpr int WIDTH = CUBE_COLUMNS * SQUARE + 2 * FRAME, HEIGHT = CUBE_ROWS * SQUARE + 2 * FRAME, PART_WIDTH = WIDTH / PARTS;

	static auto ColorAt(int x, int y) -> uint8_t {
		constexpr uint8_t STONE[] = { 184, 187, 189, 191, 193 };  // dark browns that are the same in all acts
		constexpr uint8_t BLACK = 172, LINE = 183, LIGHT = 201, SHADE = 182, SQUARE_LIGHT = 175, GOLD = 108;
		const int         edge  = std::min({ x, y, WIDTH - 1 - x, HEIGHT - 1 - y });
		if (edge < FRAME) {
			const bool lit = x == edge || y == edge;  // the light comes from the upper left
			if (edge == 0 || edge == FRAME - 1) return BLACK;
			if (edge == 1) return lit ? LIGHT : SHADE;
			if (edge == FRAME - 2) return lit ? SHADE : LIGHT;
			const auto noise = static_cast<uint32_t>(x * 73856093) ^ static_cast<uint32_t>(y * 19349663);
			return STONE[(noise ^ noise >> 13) % std::size(STONE)];
		}
		const int column = (x - FRAME) % SQUARE, row = (y - FRAME) % SQUARE;
		// A gold line around the squares for the ingredients.
		constexpr int RIGHT = OLD_CUBE_COLUMNS * SQUARE - 1, BOTTOM = OLD_CUBE_ROWS * SQUARE - 1;
		if (const int left = x - FRAME, top = y - FRAME; left <= RIGHT && top <= BOTTOM && (left == 0 || top == 0 || left == RIGHT || top == BOTTOM)) return GOLD;
		if (column == SQUARE - 1 || row == SQUARE - 1) return LINE;
		return column == 0 || row == 0 ? BLACK : SQUARE_LIGHT;
	}

	// Calls draw(request, x, y) for each part, with the left side and the last row of the part.
	template <typename Draw>
	void Paint(const d2::GridLayout& grid, Draw draw) {
		if (grid.columns != CUBE_COLUMNS || grid.rows != CUBE_ROWS) return;
		for (int part = 0; part < PARTS; ++part) {
			if (m_files[part].empty()) m_files[part] = Make(part);
			d2::PictureRequest request {};
			request.file = reinterpret_cast<d2::PictureFile*>(m_files[part].data());
			draw(request, grid.left - FRAME + part * PART_WIDTH, grid.top - FRAME + HEIGHT - 1);
		}
	}

private:
	std::vector<uint8_t> m_files[PARTS];  // the renderers keep textures of them, so they must stay at their addresses

	static auto Make(int part) -> std::vector<uint8_t> {
		Canvas canvas(0, 1 - HEIGHT, PART_WIDTH, HEIGHT);
		for (int y = 0; y < HEIGHT; ++y)
			for (int x = 0; x < PART_WIDTH; ++x) canvas.At(x, y) = ColorAt(part * PART_WIDTH + x, y);
		return MakePictureFile(Pack(canvas));
	}
};

}
