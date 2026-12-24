// Tests the lights on the trees. With two file names as arguments, it draws them over a picture of 160 x 256 pixels.
#include "../src/tree_lights.h"

#include <cstdio>
#include <set>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures; \
	} while (false)

constexpr int WIDTH = 160, HEIGHT = 256;

// A tile whose feet are at y = 0, like the trees of the game.
struct FakeTree {
	Tile                              tile {};
	std::vector<TileBlock>            blocks;
	std::vector<std::vector<uint8_t>> data;

	template <typename Filled>
	explicit FakeTree(Filled filled, const char* path = "DATA\\GLOBAL\\TILES\\Act1/Outdoors/Trees.dt1") {
		for (int by = 0; by < HEIGHT / 32; ++by)
			for (int bx = 0; bx < WIDTH / 32; ++bx) {
				auto& bytes = data.emplace_back();
				for (int y = 0; y < 32; ++y) {
					for (int x = 0; x < 32; ++x) {
						if (!filled(bx * 32 + x, by * 32 + y)) continue;
						// One pixel in each pair of numbers.
						int skip = 0;
						while (x - skip > 0 && !filled(bx * 32 + x - skip - 1, by * 32 + y)) ++skip;
						bytes.insert(bytes.end(), { static_cast<uint8_t>(skip), 1, 120 });
					}
					bytes.insert(bytes.end(), { 0, 0 });
				}
			}
		// ForEachPixel wants the blocks and their data in one place.
		size_t size = data.size() * sizeof(TileBlock);
		for (const auto& bytes : data) size += bytes.size();
		m_memory.resize(size);
		auto*  headers = reinterpret_cast<TileBlock*>(m_memory.data());
		size_t at      = data.size() * sizeof(TileBlock);
		for (size_t i = 0; i < data.size(); ++i) {
			memcpy(m_memory.data() + at, data[i].data(), data[i].size());
			headers[i]        = {};
			headers[i].x      = static_cast<int16_t>(i % 5 * 32), headers[i].y = static_cast<int16_t>(static_cast<int>(i / 5) * 32 - HEIGHT);
			headers[i].format = 0x2005, headers[i].size = static_cast<uint16_t>(data[i].size()), headers[i].data = m_memory.data() + at;
			at += data[i].size();
		}
		tile.direction = 1, tile.orientation = TILE_TREE, tile.path = path, tile.blocks = headers, tile.cacheEntry = this;
		tile.blockCount = static_cast<int32_t>(data.size()), tile.dataSize = static_cast<int32_t>(size);
	}

private:
	std::vector<uint8_t> m_memory;
};

static auto IsLeaf(int x, int y) -> bool { return y < 200 ? std::hypot(x - 80, (y - 100) * 0.75) < 72 && Scatter(x / 3 + y / 3 * 99) % 4 != 0 : std::abs(x - 80) < 8; }

static void TestTiles() {
	FakeTree   tree(IsLeaf);
	const auto bulbs = PlaceBulbs(tree.tile);
	CHECK(bulbs.size() >= 20 && bulbs.size() <= 90);
	for (const auto& bulb : bulbs) CHECK(IsLeaf(bulb.x, bulb.y + HEIGHT) && IsLeaf(bulb.x + 1, bulb.y + 1 + HEIGHT) && bulb.color >= 0 && bulb.color < 4);

	LightTiles                    lights(tree.tile, bulbs);
	std::set<std::pair<int, int>> places[LightTiles::BEATS];
	for (int beat = 0; beat < LightTiles::BEATS; ++beat) {
		auto& tile = lights.At(beat);
		CHECK(tile.direction == 1 && tile.blockCount > 4 && tile.blockCount <= 40);
		std::map<std::pair<int, int>, int> colors;
		ForEachPixel(tile, [&](int x, int y, uint8_t color) { colors[{ x, y }] = color; });
		int bright = 0;
		for (const auto& bulb : bulbs) {
			const int color = colors[{ bulb.x, bulb.y }];
			CHECK(color != 0);
			bright += color == 98 || color == 111 || color == 132 || color == 153;
		}
		CHECK(bright > static_cast<int>(bulbs.size()) / 2 && bright < static_cast<int>(bulbs.size()));  // never all, never few
		CHECK(colors.size() <= bulbs.size() * 12);
		for (int i = 0; i < tile.blockCount; ++i) {
			const auto& block = tile.blocks[i];
			CHECK(block.x >= 0 && block.x % 32 == 0 && block.x < 160 && block.y % 32 == 0 && block.texture == 0);
			// The game stops after 32 rows, wherever the data ends.
			int rows = 0;
			for (int at = 0; at < block.size;) {
				const int skip = block.data[at], count = block.data[at + 1];
				rows += skip == 0 && count == 0;
				at += 2 + count;
			}
			CHECK(rows == 32 && block.data[block.size - 1] == 0 && block.data[block.size - 2] == 0);
		}
	}
	CHECK(PlaceBulbs(FakeTree([](int x, int y) { return x < 60 && y > 200; }).tile).empty());  // a bush
	CHECK(PlaceBulbs(FakeTree([](int x, int y) { return x % 2 == 0 && y > 0; }).tile).empty());  // no place for a bulb
}

static void TestTrees() {
	FakeTree   tree(IsLeaf), wall(IsLeaf, "DATA\\GLOBAL\\TILES\\Act1/Outdoors/Walls.dt1"), cave(IsLeaf, "DATA\\GLOBAL\\TILES\\Act1/Caves/Trees.dt1");
	TreeLights lights;
	CHECK(!lights.LightsFor(&tree.tile, { 1, 1 }, 0));
	wall.tile.orientation = 1;
	lights.OnTileLoaded(&tree.tile), lights.OnTileLoaded(&wall.tile), lights.OnTileLoaded(&cave.tile), lights.OnTileLoaded(nullptr);
	int count = 0;
	for (int i = 0; i < 2000; ++i) {
		const TilePlace place { i % 50 * 160 - 3000, i / 50 * 80 + 7000 };
		auto*           first = lights.LightsFor(&tree.tile, place, 0);
		count += first != nullptr;
		CHECK(!lights.LightsFor(&wall.tile, place, 0) && !lights.LightsFor(&cave.tile, place, 0));
		if (!first) continue;
		CHECK(first->cacheEntry == &tree);
		std::set<Tile*> beats;
		for (uint32_t now = 0; now < 3200; now += 100) beats.insert(lights.LightsFor(&tree.tile, place, now));
		CHECK(beats.size() == 4 && !beats.contains(nullptr) && lights.LightsFor(&tree.tile, place, 3200) == first);
	}
	CHECK(count > 330 && count < 470);

	lights.part = 100;
	auto* before = lights.LightsFor(&tree.tile, { 1, 1 }, 0);
	CHECK(before);
	lights.OnTileLoaded(&tree.tile);  // loaded again
	CHECK(lights.LightsFor(&tree.tile, { 1, 1 }, 0) == before);
	auto* blocks = tree.tile.blocks;
	tree.tile.blocks = nullptr;
	CHECK(!lights.LightsFor(&tree.tile, { 1, 1 }, 0));
	tree.tile.blocks = blocks, tree.tile.cacheEntry = nullptr;
	CHECK(!lights.LightsFor(&tree.tile, { 1, 1 }, 0));
	tree.tile.cacheEntry = &tree, lights.part = 0;
	CHECK(!lights.LightsFor(&tree.tile, { 1, 1 }, 0));
}

int main(int count, char** arguments) {
	TestTiles();
	TestTrees();
	if (count > 2) {
		static uint8_t image[HEIGHT][WIDTH], out[HEIGHT][WIDTH * LightTiles::BEATS];
		if (FILE* file = fopen(arguments[1], "rb")) fread(image, 1, sizeof(image), file), fclose(file);
		FakeTree   tree([](int x, int y) { return image[y][x] != 0; });
		LightTiles lights(tree.tile, PlaceBulbs(tree.tile));
		for (int beat = 0; beat < LightTiles::BEATS; ++beat) ForEachPixel(lights.At(beat), [&](int x, int y, uint8_t color) { out[y + HEIGHT][beat * WIDTH + x] = color; });
		if (FILE* file = fopen(arguments[2], "wb")) fwrite(out, 1, sizeof(out), file), fclose(file);
	}
	puts(g_failures == 0 ? "tree lights: all tests passed" : "tree lights: tests failed");
	return g_failures != 0;
}
