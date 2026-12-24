#pragma once
// The Christmas theme: falling snow, blinking lights, and snow on the trees and roofs of the outdoor areas.
#include "game.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace target_finder {

constexpr int SNOW_WHITE = 255, GARLAND_WIRE = 118;  // colors of the palette
constexpr int PANEL_HEIGHT = 47;                     // of the bar with life, mana and belt

inline auto Remainder(int64_t value, int size) -> int { return static_cast<int>((value % size + size) % size); }

// A number that looks random but is the same for the same flake.
inline auto Scatter(uint32_t value) -> uint32_t {
	value = (value ^ value >> 16) * 0x45D9F3B;
	value = (value ^ value >> 16) * 0x45D9F3B;
	return value ^ value >> 16;
}

// The place of each flake depends only on the clock and the camera, so nothing needs to be stored.
inline void DrawSnowfall(const d2::DrawApi& draw, uint32_t now) {
	constexpr int MARGIN = 8;
	const int     width = *draw.screenWidth + MARGIN, height = *draw.screenHeight - PANEL_HEIGHT;
	const int     flakes = std::min(170 * (*draw.screenWidth / 32) * (*draw.screenHeight / 32) / (20 * 15), 700);  // as dense on a larger screen
	const int     cameraX = draw.cameraX(), cameraY = draw.cameraY();
	for (int i = 0; i < flakes; ++i) {
		const uint32_t random = Scatter(i + 1);
		const int      layer  = i % 5 == 0 ? 2 : i % 5 < 3 ? 1 : 0;  // the near flakes are larger, faster and fewer
		const int      speed  = 28 + layer * 22 + static_cast<int>(random >> 24) % 14;  // pixels in one second
		const double   sway   = std::sin(now % 6283185 / 1000.0 + random % 628 / 100.0) * (4 + layer * 3);
		const int64_t  fallen = static_cast<int64_t>(now) * speed / 1000;
		// The camera moves the far flakes less than the ground.
		const int x = Remainder(static_cast<int64_t>(random % 4096) + fallen / 4 - static_cast<int64_t>(cameraX) * (layer + 2) / 4 + static_cast<int>(sway), width);
		const int y = Remainder(static_cast<int64_t>(random >> 12 & 0xFFF) + fallen - static_cast<int64_t>(cameraY) * (layer + 2) / 4, height);
		if (x < 2 || x > *draw.screenWidth - 4 || y < 1 || y > height - 4) continue;
		if (layer == 2) {  // a small cross
			draw.line(x - 1, y, x + 2, y, SNOW_WHITE, 0xFF);
			draw.line(x - 1, y + 1, x + 2, y + 1, SNOW_WHITE, 0xFF);
			draw.line(x, y - 1, x, y + 2, SNOW_WHITE, 0xFF);
			draw.line(x + 1, y - 1, x + 1, y + 2, SNOW_WHITE, 0xFF);
		} else {
			draw.line(x, y, x + 1, y, SNOW_WHITE, 0xFF);
			if (layer == 1) draw.line(x, y + 1, x + 1, y + 1, SNOW_WHITE, 0xFF);
		}
	}
}

// Snow that lies on the bar at the bottom. The bar covers its lower edge.
inline void DrawSnowOnPanel(const d2::DrawApi& draw) {
	constexpr int GLOBE = 118, ROWS = 6;
	const int     left = GLOBE, right = *draw.screenWidth - GLOBE, bottom = *draw.screenHeight - PANEL_HEIGHT;
	const auto    depth = [](int x) { return 3.2 + 1.7 * std::sin(x * 0.045) + 1.1 * std::sin(x * 0.13 + 1); };
	for (int row = 0; row < ROWS; ++row) {
		int start = -1;
		for (int x = left; x <= right; ++x) {
			const bool snow = x < right && depth(x) > row;
			if (snow && start < 0) start = x;
			if (snow || start < 0) continue;
			if (x - 1 > start) draw.line(start, bottom - row, x - 1, bottom - row, SNOW_WHITE, 0xFF);
			start = -1;
		}
	}
}

// A string of lights along the top of the screen.
inline void DrawGarland(const d2::DrawApi& draw, uint32_t now) {
	constexpr int SPAN = 80, SAG = 9, STEP = 16, BLINK = 700;
	constexpr int LIT[] = { 98, 108, 132, 153 }, UNLIT[] = { 66, 101, 118, 151 };  // red, gold, green, blue
	const int     width = *draw.screenWidth;
	const auto    wire  = [](int x) {
		const double part = (x % SPAN) / static_cast<double>(SPAN);
		return 1 + static_cast<int>(std::lround(4 * SAG * part * (1 - part)));
	};
	for (int x = 0; x + STEP / 2 < width; x += STEP / 2) draw.line(x, wire(x), x + STEP / 2, wire(x + STEP / 2), GARLAND_WIRE, 0xFF);
	const int beat = static_cast<int>(now / BLINK % 4);
	for (int i = 0, x = STEP / 2; x + 3 < width; ++i, x += STEP) {
		const int  y     = wire(x) + 1;
		const bool lit   = (i + beat) % 2 == 0;
		const int  color = lit ? LIT[i % 4] : UNLIT[i % 4];
		draw.line(x, y, x + 1, y, GARLAND_WIRE, 0xFF);
		for (int row = 1; row <= 4; ++row) draw.line(row == 4 ? x : x - 1, y + row, row == 4 ? x + 1 : x + 2, y + row, color, 0xFF);
		if (lit) draw.line(x, y + 2, x + 1, y + 2, SNOW_WHITE, 0xFF);
	}
}

// The file name of a tile set, such as "act1/town/floor.dt1", without the folders before it.
inline auto TileSetName(const char* path) -> std::string {
	std::string name;
	for (; path && *path && name.size() < d2::MAX_TILE_PATH; ++path) name += *path == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(*path)));
	const auto start = name.rfind("tiles/");
	return start == std::string::npos ? name : name.substr(start + 6);
}

inline auto IsOutdoorTileSet(const std::string& name) -> bool {
	constexpr const char* FOLDERS[] = { "act1/town/", "act1/outdoors/", "act1/graveyard/", "act1/tristram/", "act1/court/", "act1/monastry/", "act2/town/",
		"act2/outdoors/", "act2/bigcliff/", "act2/ruin/", "act3/docktown/", "act3/ground/", "act3/jungle/", "act3/river/", "act3/kurast/", "act3/travincal/",
		"act4/fort/", "act4/mesa/", "expansion/town/", "expansion/siege/" };
	if (name == "act3/jungle/dungeon.dt1" || name == "act3/kurast/interior.dt1" || name == "act4/fort/interior.dt1") return false;
	return std::any_of(std::begin(FOLDERS), std::end(FOLDERS), [&](const char* folder) { return name.starts_with(folder); });
}

inline auto PaletteName(const std::string& tileSet) -> std::string {
	if (tileSet.starts_with("expansion/")) return "ACT5";
	return tileSet.size() > 3 && tileSet.starts_with("act") && tileSet[3] >= '1' && tileSet[3] <= '4' ? std::string("ACT") + tileSet[3] : "";
}

constexpr int SNOW_LEVELS = 9;

struct SnowColors {
	uint8_t covered[SNOW_LEVELS][256];  // the new palette color for each amount of snow and each color
	uint8_t light[256];                 // how light each color is
	bool    water[256];
};

// The palette holds blue, green and red for each color.
inline auto MakeSnowColors(const uint8_t (&palette)[768]) -> SnowColors {
	SnowColors colors {};
	const auto nearest = [&](double red, double green, double blue) {
		int    best = 1;
		double least = 1e9;
		for (int i = 1; i < 256; ++i) {  // color 0 is transparent
			const double r = palette[i * 3 + 2] - red, g = palette[i * 3 + 1] - green, b = palette[i * 3] - blue;
			if (const double distance = 3 * r * r + 6 * g * g + 2 * b * b; distance < least) least = distance, best = i;
		}
		return static_cast<uint8_t>(best);
	};
	for (int i = 1; i < 256; ++i) {
		const double blue = palette[i * 3], green = palette[i * 3 + 1], red = palette[i * 3 + 2];
		const double light = 0.3 * red + 0.59 * green + 0.11 * blue;
		colors.light[i]    = static_cast<uint8_t>(light);
		colors.water[i]    = blue > red * 1.35 + 8 && blue >= green;
		for (int level = 0; level < SNOW_LEVELS; ++level) {
			const double amount = static_cast<double>(level) / (SNOW_LEVELS - 1), part = 0.88 * amount;
			const double white = std::min(250.0, 180 + light * 1.3);  // the light and dark parts of the picture still show
			// Thin snow is blue like a shadow, and thick snow is white.
			const auto mix = [&](double color, double thin, double thick) { return color + (thin + (thick - thin) * amount - color) * part; };
			colors.covered[level][i] = level == 0 || colors.water[i] ? static_cast<uint8_t>(i) : nearest(mix(red, 95, white - 14), mix(green, 108, white - 8), mix(blue, 130, white));
		}
	}
	return colors;
}

// Calls the function with the place and the address of each pixel of a tile.
template <typename Function>
void ForEachPixel(const d2::Tile& tile, Function function) {
	auto* start = reinterpret_cast<uint8_t*>(tile.blocks);
	if (!start || tile.blockCount <= 0 || tile.dataSize <= 0 || static_cast<size_t>(tile.blockCount) * sizeof(d2::TileBlock) > static_cast<size_t>(tile.dataSize)) return;
	const auto* end = start + tile.dataSize;
	for (int i = 0; i < tile.blockCount; ++i) {
		const auto& block = tile.blocks[i];
		auto*       data  = block.data;
		if (data < start || data > end || block.size > end - data) continue;
		if (block.format == d2::TILE_BLOCK_DIAMOND) {  // only the pixels: 15 rows of 4, 8, up to 32 and back to 4
			for (int row = 0, at = 0; row < 15; ++row) {
				const int half = 2 * (row < 8 ? row + 1 : 15 - row);
				for (int x = 16 - half; x < 16 + half && at < block.size; ++x, ++at) function(block.x + x, block.y + row, data[at]);
			}
			continue;
		}
		// Pairs of numbers, how many pixels to skip and to draw, then the pixels to draw. A pair of zeros ends a row.
		for (int at = 0, x = 0, y = 0; at + 2 <= block.size;) {
			const int skip = data[at], count = data[at + 1];
			at += 2;
			if (skip == 0 && count == 0) {
				x = 0, ++y;
				continue;
			}
			x += skip;
			for (int k = 0; k < count && at < block.size; ++k, ++at, ++x) function(block.x + x, block.y + y, data[at]);
		}
	}
}

// Sums over rectangles of a picture, in constant time.
class AreaSums {
public:
	AreaSums(int width, int height) : m_width(width), m_height(height), m_sums(static_cast<size_t>(width + 1) * (height + 1)) {}
	void Add(int x, int y, uint32_t value) { m_sums[Index(x + 1, y + 1)] += value; }
	void Finish() {
		for (int y = 1; y <= m_height; ++y)
			for (int x = 1; x <= m_width; ++x) m_sums[Index(x, y)] += m_sums[Index(x - 1, y)] + m_sums[Index(x, y - 1)] - m_sums[Index(x - 1, y - 1)];
	}
	auto Around(int x, int y, int radius) const -> double {
		const int left = std::max(0, x - radius), right = std::min(m_width, x + radius + 1), top = std::max(0, y - radius), bottom = std::min(m_height, y + radius + 1);
		return static_cast<double>(m_sums[Index(right, bottom)] - m_sums[Index(left, bottom)] - m_sums[Index(right, top)] + m_sums[Index(left, top)]);
	}

private:
	int                   m_width, m_height;
	std::vector<uint32_t> m_sums;  // they may overflow, but the difference in Around is still right
	auto Index(int x, int y) const -> size_t { return static_cast<size_t>(y) * (m_width + 1) + x; }
};

inline auto IsPlantTileSet(const std::string& name) -> bool {
	constexpr const char* WORDS[] = { "tree", "palm", "shrub", "scrub", "plant", "prickly" };
	return std::any_of(std::begin(WORDS), std::end(WORDS), [&](const char* word) { return name.find(word, name.rfind('/') + 1) != std::string::npos; });
}

// Snow lies on the parts of a picture that stand out from what is around them, such as the ends of leaves. The rest keeps its colors.
inline void CoverTile(d2::Tile& tile, const SnowColors& colors) {
	constexpr int RADIUS = 5, MAX_SIZE = 2048;
	int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
	ForEachPixel(tile, [&](int x, int y, uint8_t) { left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y), bottom = std::max(bottom, y + 1); });
	if (left >= right || right - left > MAX_SIZE || bottom - top > MAX_SIZE) return;

	AreaSums count(right - left, bottom - top), sum = count, squares = count;
	ForEachPixel(tile, [&](int x, int y, uint8_t color) {
		const int light = colors.light[color];
		count.Add(x - left, y - top, 1), sum.Add(x - left, y - top, light), squares.Add(x - left, y - top, light * light);
	});
	count.Finish(), sum.Finish(), squares.Finish();

	const auto mean = [&](int x, int y, int radius) { return sum.Around(x, y, radius) / count.Around(x, y, radius); };
	const auto roughness = [&](int x, int y, int radius) {
		const double average = mean(x, y, radius);
		return std::sqrt(std::max(0.0, squares.Around(x, y, radius) / count.Around(x, y, radius) - average * average));
	};
	ForEachPixel(tile, [&](int x, int y, uint8_t& color) {
		x -= left, y -= top;
		const double wide   = roughness(x, y, RADIUS), detail = std::min(wide, 1.5 * roughness(x, y, 2));
		const double height = (mean(x, y, 1) - mean(x, y, RADIUS)) / (wide * 0.6 + 1);
		const double amount = std::clamp(0.5 * height - 0.05, 0.0, 1.0) * std::clamp((detail - 1) / 2, 0.0, 1.0);
		color = colors.covered[std::lround(amount * (SNOW_LEVELS - 1))][color];
	});
}

inline auto ReadPalette(const d2::TileApi& game, const std::string& name, uint8_t (&palette)[768]) -> bool {
	const auto path = "data\\global\\palette\\" + name + "\\pal.dat";
	void*      file = nullptr;
	if (!game.openFile(0, path.c_str(), &file, 1) || !file) return false;
	game.readFile(0, file, palette, sizeof(palette));  // stops the game if the file is shorter
	game.closeFile(0, file);
	return true;
}

class ChristmasTheme {
public:
	bool enabled     = true;
	bool snowfall    = true;
	bool screenEdges = true;  // the lights at the top and the snow on the bar at the bottom
	bool snowOnTrees = true;

	// Call it after the game loads the pixels of a tile.
	void OnTileLoaded(const d2::TileApi& game, d2::Tile* tile) {
		if (!tile) return;
		Forget(tile);
		const auto* colors = ColorsFor(game, *tile);
		if (!colors || !tile->blocks || tile->dataSize <= 0) return;
		const auto* start = reinterpret_cast<const uint8_t*>(tile->blocks);
		const auto  size  = static_cast<size_t>(tile->dataSize);
		if (m_bytes + size > MAX_BYTES) ForgetUnloaded(game);
		Tree* tree = nullptr;  // without room for a copy, the tree changes when the game loads it again
		if (m_bytes + size <= MAX_BYTES) {
			tree = &(m_trees[tile] = { tile->blocks, { start, start + size }, 0 });
			m_bytes += size;
		}
		if (enabled && snowOnTrees) CoverTile(*tile, *colors);
		if (tree) tree->now = HashOf(*tile);
	}

	// Call it after a change of `enabled` or `snowOnTrees`, for the trees that the game has already loaded.
	void UpdateTrees(const d2::TileApi& game) {
		ForEachLoadedTree(game, [&](d2::Tile& tile, Tree& tree) {
			if (*game.releaseTextures) (*game.releaseTextures)(&tile);  // a 3D renderer makes them again from the new pixels
			if (HashOf(tile) != tree.now) return;                       // not what the plugin left there
			memcpy(tile.blocks, tree.original.data(), tree.original.size());
			if (const auto* colors = enabled && snowOnTrees ? ColorsFor(game, tile) : nullptr) CoverTile(tile, *colors);
			tree.now = HashOf(tile);
		});
	}

	void Draw(const d2::DrawApi& draw, bool outdoors, uint32_t now) const {
		if (!enabled) return;
		if (outdoors && snowfall) DrawSnowfall(draw, now);
		if (!screenEdges) return;
		DrawSnowOnPanel(draw);
		DrawGarland(draw, now);
	}

private:
	struct Entry {
		bool       ready = false;
		SnowColors colors {};
	};
	std::map<std::string, Entry> m_colors;  // by palette

	struct Tree {
		const d2::TileBlock* blocks;
		std::vector<uint8_t> original;  // the blocks and their pixels without snow
		size_t               now;       // the hash of what the plugin left there
	};
	static constexpr size_t MAX_BYTES = 32 << 20;
	std::map<const d2::Tile*, Tree> m_trees;
	size_t                          m_bytes = 0;  // of the copies

	void Forget(const d2::Tile* tile) {
		const auto tree = m_trees.find(tile);
		if (tree == m_trees.end()) return;
		m_bytes -= tree->second.original.size();
		m_trees.erase(tree);
	}

	// The game deletes tiles without telling, so this only uses the ones in its own lists.
	template <typename Function>
	void ForEachLoadedTree(const d2::TileApi& game, Function function) {
		for (auto* set = *game.tileSets; set; set = set->next) {
			if (!set->file) continue;
			for (int i = 0; i < set->file->tileCount; ++i) {
				auto&      tile = set->file->tiles[i];
				const auto tree = m_trees.find(&tile);
				if (tree != m_trees.end() && tile.blocks && tile.blocks == tree->second.blocks && static_cast<size_t>(tile.dataSize) == tree->second.original.size()) function(tile, tree->second);
			}
		}
	}

	void ForgetUnloaded(const d2::TileApi& game) {
		std::map<const d2::Tile*, Tree> loaded;
		size_t                          bytes = 0;
		ForEachLoadedTree(game, [&](d2::Tile& tile, Tree& tree) {
			bytes += tree.original.size();
			loaded[&tile] = std::move(tree);
		});
		m_trees = std::move(loaded);
		m_bytes = bytes;
	}

	static auto HashOf(const d2::Tile& tile) -> size_t {
		return std::hash<std::string_view> {}({ reinterpret_cast<const char*>(tile.blocks), static_cast<size_t>(tile.dataSize) });
	}

	// Returns null for the tiles that never have snow.
	auto ColorsFor(const d2::TileApi& game, const d2::Tile& tile) -> const SnowColors* {
		const auto name = TileSetName(tile.path);
		if (!IsOutdoorTileSet(name)) return nullptr;
		const bool plant = IsPlantTileSet(name) && tile.orientation != d2::TILE_FLOOR && tile.orientation != d2::TILE_SHADOW;
		if (!plant && tile.orientation != d2::TILE_TREE && tile.orientation != d2::TILE_ROOF) return nullptr;
		return GetColors(game, PaletteName(name));
	}

	// Reads the palette of the act from the files of the game.
	auto GetColors(const d2::TileApi& game, const std::string& palette) -> const SnowColors* {
		if (palette.empty()) return nullptr;
		const auto [found, isNew] = m_colors.try_emplace(palette);
		auto& entry               = found->second;
		if (isNew) {
			uint8_t bytes[768];
			entry.ready = ReadPalette(game, palette, bytes);
			if (entry.ready) entry.colors = MakeSnowColors(bytes);
		}
		return entry.ready ? &entry.colors : nullptr;
	}
};

}
