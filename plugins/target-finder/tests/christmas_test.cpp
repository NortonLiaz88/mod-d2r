// Tests the Christmas theme. With a file name as argument, it also saves the drawing.
#include "../src/christmas.h"

#include <cstdio>
#include <utility>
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
				ChristmasTheme().Draw(draw, true, now);
			}
	}
	g_lines = 0;
	ChristmasTheme().Draw(draw, false, 1000);
	const int indoors = g_lines;
	g_lines           = 0;
	g_image.assign(g_image.size(), 0);
	ChristmasTheme().Draw(draw, true, 1000);
	CHECK(g_lines > indoors + 100 && g_lines < 900);
	const auto linesWith = [&](bool enabled, bool snowfall, bool screenEdges) {
		ChristmasTheme theme;
		theme.enabled = enabled, theme.snowfall = snowfall, theme.screenEdges = screenEdges;
		const int before = g_lines;
		theme.Draw(draw, true, 1000);
		return std::exchange(g_lines, before) - before;
	};
	CHECK(linesWith(false, true, true) == 0 && linesWith(true, false, false) == 0);
	CHECK(linesWith(true, false, true) == indoors && linesWith(true, true, false) == g_lines - indoors);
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
	constexpr int DARK = 40, GREEN = 41, BLUE = 42;
	for (int i = 0; i < 256; ++i) g_palette[i * 3] = g_palette[i * 3 + 1] = g_palette[i * 3 + 2] = static_cast<uint8_t>(i);
	const auto set = [](int color, uint8_t red, uint8_t green, uint8_t blue) { g_palette[color * 3] = blue, g_palette[color * 3 + 1] = green, g_palette[color * 3 + 2] = red; };
	set(DARK, 14, 20, 8), set(GREEN, 40, 60, 20), set(BLUE, 10, 30, 90);
	const TileApi game { nullptr, OpenFile, ReadFileData, CloseFile, nullptr, nullptr };

	// One diamond of grass, and one block with rows: skip 3 and draw 2, end, skip 0 and draw 1, end.
	struct Data {
		TileBlock blocks[2];
		uint8_t   diamond[256];
		uint8_t   rows[13];
	} data {};
	const auto fill = [&] {
		data           = {};
		data.blocks[0] = { 64, 0, 0, {}, TILE_BLOCK_DIAMOND, 256, {}, data.diamond };
		data.blocks[1] = { 64, 0, 0, {}, 0x2005, 13, {}, data.rows };
		for (int i = 0; i < 256; ++i) data.diamond[i] = Scatter(i + 1) % 2 ? GREEN : DARK;
		data.diamond[100] = BLUE, data.diamond[101] = 0;
		constexpr uint8_t ROWS[] = { 3, 2, GREEN, DARK, 0, 0, 0, 1, GREEN, 0, 0, 0, 0 };
		memcpy(data.rows, ROWS, sizeof(ROWS));
	};
	Tile tile {};
	tile.dataSize = sizeof(data), tile.blockCount = 2, tile.blocks = data.blocks, tile.path = "DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1";

	ChristmasTheme theme;
	const auto measure = [&](int32_t orientation, const char* path) {  // the change of the mean light
		fill();
		tile.orientation = orientation, tile.path = path;
		const Data before = data;
		theme.OnTileLoaded(game, &tile);
		double change = 0;
		for (int i = 0; i < 256; ++i) change += Light(data.diamond[i]) - Light(before.diamond[i]);
		CHECK(data.diamond[100] == BLUE && data.diamond[101] == 0);
		for (const int i : { 0, 1, 4, 5, 6, 7, 9, 10, 11, 12 }) CHECK(data.rows[i] == before.rows[i]);  // the numbers between the pixels
		return change / 256;
	};
	constexpr const char* GROUND = "DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1";
	constexpr const char* PLANTS = "DATA\\GLOBAL\\TILES\\Act1/Town/Trees.dt1";
	const double trees = measure(TILE_TREE, GROUND);
	CHECK(trees > 1 && trees < 60);  // only the parts that stand out
	CHECK(measure(TILE_ROOF, GROUND) == trees && measure(1, PLANTS) == trees);
	CHECK(measure(TILE_FLOOR, GROUND) == 0 && measure(TILE_FLOOR, PLANTS) == 0 && measure(TILE_SHADOW, PLANTS) == 0);
	CHECK(g_opened == 1 && g_closed == 1);

	const auto unchanged = [&](auto change) {
		fill();
		tile.orientation = TILE_TREE, tile.dataSize = sizeof(data), tile.blockCount = 2, tile.path = "DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1", tile.blocks = data.blocks;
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
	CHECK(unchanged([&](ChristmasTheme&) { data.blocks[1].x = 30000; }));  // too large
	CHECK(unchanged([&](ChristmasTheme&) { g_hasFile = false; }));
	g_hasFile = true;
	// Turning the theme off and on changes the trees that are already there.
	{
		TileFile file {};
		TileSet  set {}, *first = &set;
		file.tileCount = 1, file.tiles = &tile, set.file = &file;
		TileApi loaded = game;
		loaded.tileSets = &first;
		static int released = 0;
		static void(__fastcall * release)(Tile*) = [](Tile* released_tile) __fastcall { ++released, released_tile->blocks[0].texture = 0; };
		loaded.releaseTextures = &release;
		fill();
		tile.orientation = TILE_TREE, tile.dataSize = sizeof(data), tile.blockCount = 2, tile.path = GROUND, tile.blocks = data.blocks;
		const Data     bare = data;
		ChristmasTheme other;
		const auto     toggle = [&] { other.enabled = !other.enabled, other.UpdateTrees(loaded); };
		other.OnTileLoaded(loaded, &tile);
		const Data snowy = data;
		CHECK(memcmp(&bare, &snowy, sizeof(data)) != 0);
		toggle();
		CHECK(!other.enabled && memcmp(&data, &bare, sizeof(data)) == 0);
		toggle();
		CHECK(other.enabled && memcmp(&data, &snowy, sizeof(data)) == 0);
		other.snowOnTrees = false, other.UpdateTrees(loaded);
		CHECK(memcmp(&data, &bare, sizeof(data)) == 0);
		other.snowOnTrees = true, other.UpdateTrees(loaded);
		CHECK(memcmp(&data, &snowy, sizeof(data)) == 0);
		// The game put something else there, removed the pixels, or removed the file.
		data.diamond[0] ^= 1;
		const Data strange = data;
		toggle();
		CHECK(memcmp(&data, &strange, sizeof(data)) == 0);
		tile.blocks = nullptr;
		toggle();
		first = nullptr;
		toggle();
		// A tree that the game loaded with the theme off.
		first = &set, tile.blocks = data.blocks, data = bare;
		CHECK(!other.enabled);
		other.OnTileLoaded(loaded, &tile);
		CHECK(memcmp(&data, &bare, sizeof(data)) == 0);
		toggle();
		CHECK(memcmp(&data, &snowy, sizeof(data)) == 0);
	}
	// A row that claims more pixels than the block has.
	fill();
	data.rows[12] = GREEN, data.rows[10] = 200, data.blocks[1].size = 12;
	theme.OnTileLoaded(game, &tile);
	CHECK(data.rows[12] == GREEN);
}

static void TestSpeed() {
	static struct {
		TileBlock blocks[25];
		uint8_t   pixels[25][256];
	} data;
	uint8_t palette[768];
	for (int i = 0; i < 768; ++i) palette[i] = static_cast<uint8_t>(i / 3);
	const auto colors = MakeSnowColors(palette);
	for (int i = 0; i < 25; ++i) {
		data.blocks[i] = { static_cast<int16_t>((i % 5 - i / 5) * 16 + 64), static_cast<int16_t>((i % 5 + i / 5) * 8), 0, {}, TILE_BLOCK_DIAMOND, 256, {}, data.pixels[i] };
		for (int k = 0; k < 256; ++k) data.pixels[i][k] = static_cast<uint8_t>(Scatter(i * 256 + k) % 60);
	}
	Tile tile {};
	tile.dataSize = sizeof(data), tile.blockCount = 25, tile.blocks = data.blocks;
	CoverTile(tile, colors);
	const auto start = GetTickCount();
	for (int i = 0; i < 200; ++i) CoverTile(tile, colors);
	printf("christmas: %.2f ms for a tile\n", (GetTickCount() - start) / 200.0);
}

int main(int count, char** arguments) {
	TestNames();
	TestTiles();
	TestSpeed();
	TestDrawing(count > 1 ? arguments[1] : nullptr);
	puts(g_failures == 0 ? "christmas: all tests passed" : "christmas: tests failed");
	return g_failures != 0;
}
