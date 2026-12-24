// Tests the Christmas theme. With a file name as argument, it also saves the drawing.
#include "../src/christmas.h"

#include <cstdio>
#include <vector>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static int                  g_width = 640, g_height = 480, g_cameraX = 0, g_cameraY = 0, g_lines = 0;
static std::vector<uint8_t> g_image;
static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int) {
	++g_lines;
	CHECK(x1 >= 0 && y1 >= 0 && x2 < g_width && y2 <= g_height - PANEL_HEIGHT && x1 <= x2 && (x1 != x2 || y1 != y2));
	const int steps = std::max(x2 - x1, std::abs(y2 - y1));
	for (int i = 0; i <= steps; ++i) g_image[(y1 + (y2 - y1) * i / steps) * g_width + x1 + (x2 - x1) * i / steps] = static_cast<uint8_t>(color);
}
static auto __stdcall CameraX() -> int { return g_cameraX; }
static auto __stdcall CameraY() -> int { return g_cameraY; }

static auto MakeDraw() -> DrawApi {
	DrawApi draw {};
	draw.line = DrawLine, draw.cameraX = CameraX, draw.cameraY = CameraY;
	draw.screenWidth = &g_width, draw.screenHeight = &g_height;
	return draw;
}

static void TestDrawing(const char* file) {
	const auto draw = MakeDraw();
	for (const auto& [width, height] : { std::pair { 800, 600 }, { 640, 480 } }) {
		g_width = width, g_height = height;
		g_image.assign(static_cast<size_t>(width) * height, 0);
		for (const uint32_t now : { 0u, 12345u, 0x7FFFFFFFu, 0xFFFFFFFFu })
			for (const int camera : { 0, -90000, 123456 }) {
				g_cameraX = camera, g_cameraY = camera / 2 + 7;
				ChristmasTheme::Draw(draw, true, now);
			}
	}
	g_lines = 0;
	ChristmasTheme::Draw(draw, false, 1000);
	const int indoors = g_lines;
	g_lines           = 0;
	g_image.assign(g_image.size(), 0);
	ChristmasTheme::Draw(draw, true, 1000);
	CHECK(g_lines > indoors + 100 && g_lines < 900);
	if (file) {
		if (FILE* out = fopen(file, "wb")) {
			fwrite(g_image.data(), 1, g_image.size(), out);
			fclose(out);
		}
	}
}

static void TestNames() {
	const auto outdoors = [](const char* path) { return IsOutdoorTileSet(TileSetName(path)); };
	CHECK(TileSetName("DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1") == "act1/town/floor.dt1");
	CHECK(outdoors("DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1") && outdoors("data\\global\\Tiles\\ACT3\\Kurast\\sets.dt1") && outdoors("DATA\\GLOBAL\\TILES\\Expansion/Siege/snow.dt1"));
	CHECK(!outdoors("DATA\\GLOBAL\\TILES\\Act1/Caves/Cave.dt1") && !outdoors("DATA\\GLOBAL\\TILES\\Act3/Jungle/Dungeon.dt1") && !outdoors("") && !outdoors(nullptr));
	CHECK(PaletteName("act3/kurast/sets.dt1") == "ACT3" && PaletteName("expansion/town/tent.dt1") == "ACT5" && PaletteName("act9/").empty() && PaletteName("").empty());
}

static uint8_t g_palette[768];
static int     g_opened = 0, g_closed = 0;
static bool    g_hasFile = true;
static auto __fastcall OpenFile(int, const char* path, void** file, int quiet) -> int {
	CHECK(strcmp(path, "data\\global\\palette\\ACT1\\pal.dat") == 0 && quiet == 1);
	++g_opened;
	*file = g_hasFile ? g_palette : nullptr;
	return g_hasFile;
}
static void __fastcall ReadFileData(int, void* file, void* data, int size) {
	CHECK(file == g_palette && size == 768);
	memcpy(data, file, size);
}
static void __fastcall CloseFile(int, void*) { ++g_closed; }

static auto Light(int color) -> double { return 0.3 * g_palette[color * 3 + 2] + 0.59 * g_palette[color * 3 + 1] + 0.11 * g_palette[color * 3]; }

static void TestTiles() {
	constexpr int GREEN = 40, BLUE = 41, BRIGHT = 42;
	for (int i = 0; i < 256; ++i) g_palette[i * 3] = g_palette[i * 3 + 1] = g_palette[i * 3 + 2] = static_cast<uint8_t>(i);
	const auto set = [](int color, uint8_t red, uint8_t green, uint8_t blue) { g_palette[color * 3] = blue, g_palette[color * 3 + 1] = green, g_palette[color * 3 + 2] = red; };
	set(GREEN, 20, 60, 10), set(BLUE, 10, 30, 90), set(BRIGHT, 120, 160, 60);
	const TileApi game { nullptr, OpenFile, ReadFileData, CloseFile };

	// One diamond, and one block with rows: skip 3 and draw 2, end, skip 0 and draw 1, end.
	struct Data {
		TileBlock blocks[2];
		uint8_t   diamond[256];
		uint8_t   rows[13];
	} data {};
	const auto fill = [&] {
		data           = {};
		data.blocks[0] = { {}, TILE_BLOCK_DIAMOND, 256, {}, data.diamond };
		data.blocks[1] = { {}, 0x2005, 13, {}, data.rows };
		std::fill(std::begin(data.diamond), std::end(data.diamond), static_cast<uint8_t>(GREEN));
		data.diamond[7] = BLUE, data.diamond[8] = 0;
		constexpr uint8_t ROWS[] = { 3, 2, GREEN, BRIGHT, 0, 0, 0, 1, GREEN, 0, 0, 0, 0 };
		memcpy(data.rows, ROWS, sizeof(ROWS));
	};
	Tile tile {};
	tile.dataSize = sizeof(data), tile.blockCount = 2, tile.blocks = data.blocks, tile.path = "DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1";

	ChristmasTheme theme;
	fill();
	theme.OnTileLoaded(game, &tile);
	CHECK(Light(data.diamond[0]) > 150 && data.diamond[7] == BLUE && data.diamond[8] == 0);
	CHECK(data.rows[0] == 3 && data.rows[1] == 2 && Light(data.rows[2]) > 150 && Light(data.rows[3]) > Light(data.rows[2]) && data.rows[4] == 0 && data.rows[7] == 1 && Light(data.rows[8]) > 150);
	theme.OnTileLoaded(game, &tile);
	CHECK(g_opened == 1 && g_closed == 1);

	// Only the light parts of a tree.
	fill();
	tile.orientation = TILE_TREE;
	theme.OnTileLoaded(game, &tile);
	CHECK(data.rows[2] == GREEN && Light(data.rows[3]) > Light(BRIGHT) + 30);

	const auto unchanged = [&](auto change) {
		fill();
		tile.orientation = TILE_FLOOR, tile.dataSize = sizeof(data), tile.blockCount = 2, tile.path = "DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1", tile.blocks = data.blocks;
		ChristmasTheme other;
		change(other);
		const Data before = data;
		other.OnTileLoaded(game, &tile);
		return memcmp(&before, &data, sizeof(data)) == 0;
	};
	CHECK(!unchanged([](ChristmasTheme&) {}));
	CHECK(unchanged([](ChristmasTheme& other) { other.enabled = false; }));
	CHECK(unchanged([&](ChristmasTheme&) { tile.orientation = 1; }));  // a wall
	CHECK(unchanged([&](ChristmasTheme&) { tile.path = "DATA\\GLOBAL\\TILES\\Act1/Crypt/Floor.dt1"; }));
	CHECK(unchanged([&](ChristmasTheme&) { tile.dataSize = 20; }));
	CHECK(unchanged([&](ChristmasTheme&) { tile.blockCount = 0; }));
	CHECK(unchanged([&](ChristmasTheme&) { tile.blocks = nullptr; }));
	CHECK(unchanged([&](ChristmasTheme&) { data.blocks[0].size = 5000, data.blocks[1].data = nullptr; }));
	CHECK(unchanged([&](ChristmasTheme&) { g_hasFile = false; }));
	g_hasFile = true;
	// A row that claims more pixels than the block has.
	fill();
	data.rows[12] = GREEN, data.rows[10] = 200, data.blocks[1].size = 12;
	theme.OnTileLoaded(game, &tile);
	CHECK(data.rows[12] == GREEN);
}

int main(int count, char** arguments) {
	TestNames();
	TestTiles();
	TestDrawing(count > 1 ? arguments[1] : nullptr);
	puts(g_failures == 0 ? "christmas: all tests passed" : "christmas: tests failed");
	return g_failures != 0;
}
