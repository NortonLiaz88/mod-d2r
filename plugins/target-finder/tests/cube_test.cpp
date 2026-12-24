// Tests the larger cube and the stamina.
#include "../src/cube.h"
#include "../src/stamina.h"

#include <cstdio>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static void TestTable() {
	std::vector<InventoryRow> rows(32);
	const auto reset = [&] {
		rows[9]  = { 0, 321, 220, 442, { 3, 4, 0, 118, 205, 139, 253, 29, 29 }, {} };
		rows[25] = { 80, 401, 280, 502, { 3, 4, 0, 198, 285, 199, 313, 29, 29 }, {} };
	};
	reset();
	CHECK(EnlargeCube(rows.data(), 32));
	const auto &small = rows[9].grid, &large = rows[25].grid;
	CHECK(small.columns == 10 && small.rows == 7 && small.left == 16 && small.right == 305 && small.top == 52 && small.bottom == 253);
	CHECK(large.columns == 10 && large.rows == 7 && large.left == 96 && large.right == 385 && large.top == 112 && large.bottom == 313);
	CHECK(rows[8].grid.columns == 0 && rows[10].grid.columns == 0);
	CHECK(!EnlargeCube(rows.data(), 32) && large.left == 96);  // only once
	reset();
	rows[25].grid.columns = 4;  // another mod
	CHECK(!EnlargeCube(rows.data(), 32) && small.columns == 3);
	reset();
	CHECK(!EnlargeCube(rows.data(), 20) && !EnlargeCube(nullptr, 32) && small.columns == 3);
}

static void TestPlaces() {
	Unit      gem {};
	Unit*     squares[70] {};
	ItemGrid  grids[6] {};
	Inventory inventory {};
	inventory.grids = grids, inventory.gridCount = 6;
	CHECK(!UsesNewPlaces(nullptr) && !UsesNewPlaces(&inventory));
	grids[5].width = 10, grids[5].height = 7, grids[5].items = squares;
	CHECK(!UsesNewPlaces(&inventory));
	for (int i = 0; i < 70; ++i) {
		squares[i] = &gem;
		CHECK(UsesNewPlaces(&inventory) == (i % 10 >= 3 || i / 10 >= 4));
		squares[i] = nullptr;
	}
	grids[5].width = 3, grids[5].height = 4;
	std::fill(std::begin(squares), std::end(squares), &gem);
	CHECK(!UsesNewPlaces(&inventory));
	inventory.gridCount = 5;
	CHECK(!UsesNewPlaces(&inventory));

	auto names = ChangeName(L"", L"Ana", true);
	names      = ChangeName(names, L"An", true);
	names      = ChangeName(names, L"Bo_b", true);
	CHECK(names == L"Ana,An,Bo_b" && ChangeName(names, L"An", true) == names && ChangeName(names, L"A", false) == names);
	CHECK(ChangeName(names, L"An", false) == L"Ana,Bo_b" && ChangeName(names, L"Ana", false) == L"An,Bo_b" && ChangeName(names, L"Bo_b", false) == L"Ana,An");
	CHECK(ChangeName(L"Ana", L"Ana", false).empty() && ChangeName(names, L"", true) == names);
}

static void TestIngredients() {
	Unit        gem {}, rune {}, spear {}, armor {};
	Unit*       squares[70] {};
	ItemGrid    grids[6] {};
	Inventory   inventory {};
	Ingredients ingredients;
	inventory.grids = grids, inventory.gridCount = 6;
	CHECK(!ingredients.Read(nullptr) && !ingredients.Read(&inventory));
	grids[5].width = 10, grids[5].height = 7, grids[5].items = squares;
	const auto put = [&](Unit& item, int x, int y, int width, int height) {
		for (int row = y; row < y + height; ++row)
			for (int column = x; column < x + width; ++column) squares[row * 10 + column] = &item;
	};
	CHECK(!ingredients.Read(&inventory));
	put(gem, 2, 3, 1, 1);
	CHECK(!ingredients.Read(&inventory) && ingredients.Contains(&gem));  // nothing else, like the original game
	put(rune, 3, 0, 1, 1);
	put(armor, 0, 0, 2, 3);
	CHECK(ingredients.Read(&inventory) && ingredients.Contains(&gem) && ingredients.Contains(&armor) && !ingredients.Contains(&rune));
	put(spear, 2, 1, 2, 2);  // only half inside
	CHECK(ingredients.Read(&inventory) && !ingredients.Contains(&spear) && ingredients.Contains(&gem));
	std::fill(std::begin(squares), std::end(squares), nullptr);
	CHECK(!ingredients.Read(&inventory) && !ingredients.Contains(&gem));
}

static void TestBackup() {
	const std::wstring saves = L"build\\cube test\\";
	_wsystem((L"rmdir /s /q \"" + saves + L"\" 2>nul").c_str());
	const auto write = [&](const wchar_t* name, const char* text) {
		FILE* file = _wfopen((saves + name).c_str(), L"wb");
		CHECK(file);
		if (file) fputs(text, file), fclose(file);
	};
	const auto size = [](const std::wstring& path) {
		WIN32_FILE_ATTRIBUTE_DATA file {};
		return GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &file) ? static_cast<int>(file.nFileSizeLow) : -1;
	};
	CHECK(BackUpCharacters(saves, L"backup").empty());  // no folder
	CreateDirectoryW(saves.c_str(), nullptr);
	CreateDirectoryW((saves + L"other").c_str(), nullptr);
	write(L"Ana.key", "keys");
	CHECK(BackUpCharacters(saves, L"backup").empty());  // no characters
	write(L"Ana.D2S", "character");
	const auto folder = BackUpCharacters(saves, L"backup");
	CHECK(folder == saves + L"backup-2" && size(folder + L"\\Ana.D2S") == 9 && size(folder + L"\\Ana.key") == 4 && size(folder + L"\\other") == -1);
	CHECK(BackUpCharacters(saves, L"backup") == saves + L"backup-3" && size(saves + L"Ana.D2S") == 9);
	_wsystem((L"rmdir /s /q \"" + saves + L"\"").c_str());
}

static void TestSaveSize() {
	SaveSize size;
	CHECK(size.Update(3000, 1, 1400) == 3000);
	CHECK(size.Update(3000, 1, 1428) == 3028);  // two more gems, not saved yet
	CHECK(size.Update(3030, 2, 1428) == 3030);
	size.Forget();
	CHECK(size.Update(5000, 2, 100) == 5000);
}

static void TestPanel() {
	CubePanel  panel;
	GridLayout grid { 10, 7, 0, 96, 385, 112, 313, 29, 29 };
	int        parts = 0;
	std::vector<int> screen(800 * 600, -1);
	panel.Paint(grid, [&](PictureRequest& request, int x, int y) {
		const auto canvas = Unpack(*request.file->picture);
		CHECK(canvas && request.file->picture->textures && request.frame == 0 && canvas->width <= 256);
		for (int row = 0; canvas && row < canvas->height; ++row)
			for (int column = 0; column < canvas->width; ++column) {
				auto& pixel = screen[(y + canvas->top + row) * 800 + x + canvas->left + column];
				CHECK(pixel == -1);
				pixel = canvas->At(column, row);
			}
		++parts;
	});
	CHECK(parts == 2);
	const auto isPainted = [&](int x, int y) { return screen[y * 800 + x] != -1; };
	CHECK(isPainted(90, 106) && isPainted(391, 320) && !isPainted(89, 106) && !isPainted(392, 320) && !isPainted(90, 105) && !isPainted(90, 321));
	for (int row = 0; row < 7; ++row) CHECK(screen[(112 + row * 29 + 14) * 800 + 96 + 14] == screen[(112 + 14) * 800 + 96 + 14]);
	grid.columns = 3;
	panel.Paint(grid, [&](PictureRequest&, int, int) { ++parts; });
	CHECK(parts == 2);
	if (FILE* file = fopen("build/cube_panel.raw", "wb")) {
		for (const int pixel : screen) fputc(pixel < 0 ? 0 : pixel, file);
		fclose(file);
	}
}

static void TestStamina() {
	StaminaSaver saver;
	const auto run = [&](int choice, int change) {
		saver.choice = choice;
		int total    = 0;
		for (int i = 0; i < 300; ++i) total += saver.Reduce(change);
		return total;
	};
	CHECK(run(0, -40) == -12000 && run(1, -41) == -6150 && run(2, -40) == -4000 && run(3, -1) == -60 && run(4, -40) == 0);
	CHECK(saver.Reduce(5) == 5);
	saver.choice = 2;
	CHECK(saver.Reduce(5) == 5 && saver.Reduce(0) == 0);
}

int main() {
	TestTable();
	TestPlaces();
	TestIngredients();
	TestBackup();
	TestSaveSize();
	TestPanel();
	TestStamina();
	if (g_failures == 0) puts("cube: all checks passed");
	return g_failures != 0;
}
