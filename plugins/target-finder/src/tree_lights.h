#pragma once
// Strings of blinking lights on a few of the trees.
#include "christmas.h"

#include <array>
#include <memory>
#include <optional>

namespace target_finder {

struct Bulb {
	int x, y;   // of its upper left pixel, from the point where the game draws the tile
	int color;  // red, gold, green or blue
};

constexpr int TILE_COLUMNS = 5, BLOCK_SIZE = 32;  // the game lights a wall or tree by columns of 32 pixels

// Finds places for the bulbs along strings that hang around the tree. Returns none if the tree is small.
inline auto PlaceBulbs(const d2::Tile& tile) -> std::vector<Bulb> {
	constexpr int WIDTH = TILE_COLUMNS * BLOCK_SIZE, MAX_HEIGHT = 1024, LEAST_HEIGHT = 70, LEAST_PIXELS = 1200, LEAST_BULBS = 8;
	constexpr int SPACE = 26, STEP = 11, REACH = 4;  // between the strings, between the bulbs, and how far a bulb looks for a branch
	int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN, count = 0;
	ForEachPixel(tile, [&](int x, int y, uint8_t) { left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y), bottom = std::max(bottom, y + 1), ++count; });
	if (count < LEAST_PIXELS || left < 0 || right > WIDTH || bottom - top < LEAST_HEIGHT || bottom - top > MAX_HEIGHT) return {};
	std::vector<bool> filled(static_cast<size_t>(WIDTH) * (bottom - top));
	ForEachPixel(tile, [&](int x, int y, uint8_t) { filled[static_cast<size_t>(y - top) * WIDTH + x] = true; });
	const auto fits = [&](int x, int y) {
		if (x < 1 || x + 2 >= WIDTH || y < top || y + 1 >= bottom) return false;
		const auto at = [&](int px, int py) -> bool { return filled[static_cast<size_t>(py - top) * WIDTH + px]; };
		return at(x, y) && at(x + 1, y) && at(x, y + 1) && at(x + 1, y + 1);
	};

	std::vector<Bulb> bulbs;
	const int         last = top + (bottom - top) * 4 / 5;  // no lights at the foot of the trunk
	for (int string = 0, start = top + 8; start < last + SPACE; ++string, start += SPACE) {
		int color = string;
		for (int x = left + 3 + string % 2 * STEP / 2; x < right; x += STEP) {
			const double part = static_cast<double>(x - left) / (right - left);
			const int    y    = start + static_cast<int>(std::lround(28 * part * (1 - part) - 14 * part));  // it hangs, and goes up to the right
			for (int k = 0; k <= 2 * REACH; ++k) {
				const int row = y + (k % 2 ? 1 : -1) * ((k + 1) / 2);
				if (row >= last || !fits(x, row)) continue;
				bulbs.push_back({ x, row, color++ % 4 });
				break;
			}
		}
	}
	return static_cast<int>(bulbs.size()) >= LEAST_BULBS ? bulbs : std::vector<Bulb> {};
}

// Tiles with nothing but the bulbs, one for each beat. The renderers keep textures of them, so they must stay at their addresses.
class LightTiles {
public:
	static constexpr int BEATS = 4;

	LightTiles(const d2::Tile& tree, const std::vector<Bulb>& bulbs) {
		for (int beat = 0; beat < BEATS; ++beat) Make(tree, bulbs, beat);
	}
	LightTiles(const LightTiles&)                    = delete;
	auto operator=(const LightTiles&) -> LightTiles& = delete;

	auto At(uint32_t beat) -> d2::Tile& { return m_tiles[beat % BEATS]; }

private:
	std::array<d2::Tile, BEATS>             m_tiles {};
	std::array<std::vector<uint8_t>, BEATS> m_bytes;

	void Make(const d2::Tile& tree, const std::vector<Bulb>& bulbs, int beat) {
		constexpr uint8_t BRIGHT[] = { 98, 111, 132, 153 }, GLOW[] = { 8, 11, 122, 145 }, DARK[] = { 49, 60, 116, 137 };  // the same in every act
		using Block                = std::array<uint8_t, BLOCK_SIZE * BLOCK_SIZE>;
		std::map<std::pair<int, int>, Block> blocks;  // by row and column
		const auto put = [&](int x, int y, uint8_t color, bool over) {
			if (x < 0 || x >= TILE_COLUMNS * BLOCK_SIZE) return;
			const int row   = y >= 0 ? y / BLOCK_SIZE : -((-y + BLOCK_SIZE - 1) / BLOCK_SIZE);
			auto&     pixel = blocks[{ row, x / BLOCK_SIZE }][(y - row * BLOCK_SIZE) * BLOCK_SIZE + x % BLOCK_SIZE];
			if (over || pixel == 0) pixel = color;
		};
		for (size_t i = 0; i < bulbs.size(); ++i) {
			const auto& bulb = bulbs[i];
			const bool  lit  = static_cast<int>(i * 7 / 3 % BEATS) != beat;  // most of them are on, and a few take turns to rest
			for (int k = 0; k < 4; ++k) put(bulb.x + k % 2, bulb.y + k / 2, lit ? BRIGHT[bulb.color] : DARK[bulb.color], true);
			if (!lit) continue;
			for (int k = 0; k < 2; ++k) {
				put(bulb.x + k, bulb.y - 1, GLOW[bulb.color], false), put(bulb.x + k, bulb.y + 2, GLOW[bulb.color], false);
				put(bulb.x - 1, bulb.y + k, GLOW[bulb.color], false), put(bulb.x + 2, bulb.y + k, GLOW[bulb.color], false);
			}
		}

		auto&               bytes = m_bytes[beat];
		std::vector<size_t> starts;
		bytes.resize(blocks.size() * sizeof(d2::TileBlock));
		for (const auto& [place, pixels] : blocks) {
			starts.push_back(bytes.size());
			// Pairs of numbers, how many pixels to skip and to draw, then the pixels to draw. A pair of zeros ends a row.
			for (int y = 0; y < BLOCK_SIZE; ++y) {
				const auto* row = &pixels[static_cast<size_t>(y) * BLOCK_SIZE];
				for (int x = 0; x < BLOCK_SIZE;) {
					const int from = x;
					while (x < BLOCK_SIZE && row[x] == 0) ++x;
					const int first = x;
					while (x < BLOCK_SIZE && row[x] != 0) ++x;
					if (first == x) break;  // the rest is empty
					bytes.push_back(static_cast<uint8_t>(first - from)), bytes.push_back(static_cast<uint8_t>(x - first));
					bytes.insert(bytes.end(), row + first, row + x);
				}
				bytes.push_back(0), bytes.push_back(0);
			}
		}
		starts.push_back(bytes.size());
		auto*  headers = reinterpret_cast<d2::TileBlock*>(bytes.data());
		size_t i       = 0;
		for (const auto& [place, pixels] : blocks) {
			headers[i].x      = static_cast<int16_t>(place.second * BLOCK_SIZE);
			headers[i].y      = static_cast<int16_t>(place.first * BLOCK_SIZE);
			headers[i].format = TILE_BLOCK_ROWS;
			headers[i].size   = static_cast<uint16_t>(starts[i + 1] - starts[i]);
			headers[i].data   = bytes.data() + starts[i];
			++i;
		}
		auto& tile = m_tiles[beat];
		tile       = tree;
		tile.blocks = headers, tile.blockCount = static_cast<int32_t>(blocks.size()), tile.dataSize = static_cast<int32_t>(bytes.size());
		tile.path = nullptr, tile.cacheEntry = nullptr;
	}

	static constexpr uint16_t TILE_BLOCK_ROWS = 0x2005;
};

class TreeLights {
public:
	int part = 20;  // how many of 100 trees have lights

	// Call it after the game loads the pixels of a tile.
	void OnTileLoaded(const d2::Tile* tile) {
		if (!tile) return;
		m_trees.erase(tile);
		if (!tile->blocks || !IsTree(*tile)) return;
		const auto bulbs = PlaceBulbs(*tile);
		if (bulbs.empty()) return;
		std::vector<int> key { tile->direction };
		for (const auto& bulb : bulbs) key.insert(key.end(), { bulb.x, bulb.y });
		auto& lights = m_lights[key];
		if (!lights) lights = std::make_unique<LightTiles>(*tile, bulbs);
		m_trees[tile] = { tile->blocks, lights.get() };
	}

	// Returns the tile with the lights for one tree, or null if it has none. Call it after the game draws the tree.
	auto LightsFor(const d2::Tile* tile, const d2::TilePlace& place, uint32_t now) -> d2::Tile* {
		constexpr uint32_t BEAT = 800;  // in milliseconds
		const auto         tree = m_trees.find(tile);
		if (tree == m_trees.end() || !tile->blocks || tile->blocks != tree->second.blocks || !tile->cacheEntry) return nullptr;
		const uint32_t random = Scatter(static_cast<uint32_t>(place.x) * 73856093 ^ static_cast<uint32_t>(place.y) * 19349663);
		if (static_cast<int>(random % 100) >= part) return nullptr;
		auto& lights      = tree->second.lights->At((now + (random >> 8) % (BEAT * LightTiles::BEATS)) / BEAT);
		lights.cacheEntry = tile->cacheEntry;  // without it, the game would read the tile from its file
		return &lights;
	}

private:
	struct Tree {
		const d2::TileBlock* blocks;
		LightTiles*          lights;
	};
	std::map<const d2::Tile*, Tree>                         m_trees;
	std::map<std::vector<int>, std::unique_ptr<LightTiles>> m_lights;  // by the places of the bulbs; never deleted

	static auto IsTree(const d2::Tile& tile) -> bool {
		const auto name = TileSetName(tile.path);
		if (!IsOutdoorTileSet(name) || tile.orientation == d2::TILE_FLOOR || tile.orientation == d2::TILE_SHADOW || tile.orientation == d2::TILE_ROOF) return false;
		return tile.orientation == d2::TILE_TREE || IsPlantTileSet(name);
	}
};

}
