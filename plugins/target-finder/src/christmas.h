#pragma once
// The Christmas theme: falling snow, blinking lights, and snow on the ground of the outdoor areas.
#include "game.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <string>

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
	constexpr int FLAKES = 170, MARGIN = 8;
	const int     width = *draw.screenWidth + MARGIN, height = *draw.screenHeight - PANEL_HEIGHT;
	const int     cameraX = draw.cameraX(), cameraY = draw.cameraY();
	for (int i = 0; i < FLAKES; ++i) {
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

struct SnowColors {
	uint8_t ground[256];  // the new palette color for each one: everything but water turns to snow
	uint8_t trees[256];   // only the light parts do
};

// The palette holds blue, green and red for each color.
inline auto MakeSnowColors(const uint8_t (&palette)[768]) -> SnowColors {
	SnowColors colors;
	const auto nearest = [&](double red, double green, double blue) {
		int    best = 1;
		double least = 1e9;
		for (int i = 1; i < 256; ++i) {  // color 0 is transparent
			const double r = palette[i * 3 + 2] - red, g = palette[i * 3 + 1] - green, b = palette[i * 3] - blue;
			if (const double distance = 3 * r * r + 6 * g * g + 2 * b * b; distance < least) least = distance, best = i;
		}
		return static_cast<uint8_t>(best);
	};
	colors.ground[0] = colors.trees[0] = 0;
	for (int i = 1; i < 256; ++i) {
		const double blue = palette[i * 3], green = palette[i * 3 + 1], red = palette[i * 3 + 2];
		colors.ground[i] = colors.trees[i] = static_cast<uint8_t>(i);
		if (blue > red * 1.35 + 8 && blue >= green) continue;  // water
		const double light = 0.3 * red + 0.59 * green + 0.11 * blue;
		const double snow  = std::min(245.0, 135 + light * 1.4);
		const auto   mix   = [&](double part) {
			return nearest(red + (snow * 0.92 - red) * part, green + (snow * 0.96 - green) * part, blue + (snow - blue) * part);
		};
		colors.ground[i] = mix(0.9);
		if (const double part = std::clamp((light - 50) / 50, 0.0, 0.9); part > 0) colors.trees[i] = mix(part);
	}
	return colors;
}

// Changes the pixels of a tile that the game has just loaded.
inline void CoverTile(d2::Tile& tile, const SnowColors& colors) {
	const bool ground = tile.orientation == d2::TILE_FLOOR || tile.orientation == d2::TILE_ROOF;
	if (!ground && tile.orientation != d2::TILE_TREE) return;
	const auto* map   = ground ? colors.ground : colors.trees;
	auto*       start = reinterpret_cast<uint8_t*>(tile.blocks);
	if (!start || tile.blockCount <= 0 || tile.dataSize <= 0 || static_cast<size_t>(tile.blockCount) * sizeof(d2::TileBlock) > static_cast<size_t>(tile.dataSize)) return;
	const auto* end = start + tile.dataSize;
	for (int i = 0; i < tile.blockCount; ++i) {
		const auto& block = tile.blocks[i];
		auto*       data  = block.data;
		if (data < start || data > end || block.size > end - data) continue;
		if (block.format == d2::TILE_BLOCK_DIAMOND) {  // only the pixels, one after the other
			for (int k = 0; k < block.size; ++k) data[k] = map[data[k]];
			continue;
		}
		// Pairs of numbers, how many pixels to skip and to draw, then the pixels to draw. A pair of zeros ends a row.
		for (int at = 0; at + 2 <= block.size;) {
			const int count = data[at + 1];
			at += 2;
			for (int k = 0; k < count && at < block.size; ++k, ++at) data[at] = map[data[at]];
		}
	}
}

class ChristmasTheme {
public:
	bool enabled = true;

	// Call it after the game loads the pixels of a tile.
	void OnTileLoaded(const d2::TileApi& game, d2::Tile* tile) {
		if (!enabled || !tile) return;
		const auto name = TileSetName(tile->path);
		if (!IsOutdoorTileSet(name)) return;
		if (const auto* colors = GetColors(game, PaletteName(name))) CoverTile(*tile, *colors);
	}

	static void Draw(const d2::DrawApi& draw, bool outdoors, uint32_t now) {
		if (outdoors) DrawSnowfall(draw, now);
		DrawSnowOnPanel(draw);
		DrawGarland(draw, now);
	}

private:
	struct Entry {
		bool       ready = false;
		SnowColors colors {};
	};
	std::map<std::string, Entry> m_colors;  // by palette

	// Reads the palette of the act from the files of the game.
	auto GetColors(const d2::TileApi& game, const std::string& palette) -> const SnowColors* {
		if (palette.empty()) return nullptr;
		const auto [found, isNew] = m_colors.try_emplace(palette);
		auto& entry               = found->second;
		if (isNew) {
			const auto path = "data\\global\\palette\\" + palette + "\\pal.dat";
			void*      file = nullptr;
			uint8_t    bytes[768];
			if (game.openFile(0, path.c_str(), &file, 1) && file) {
				game.readFile(0, file, bytes, sizeof(bytes));  // stops the game if the file is shorter
				game.closeFile(0, file);
				entry.colors = MakeSnowColors(bytes);
				entry.ready  = true;
			}
		}
		return entry.ready ? &entry.colors : nullptr;
	}
};

}
