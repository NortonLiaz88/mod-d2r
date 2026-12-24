#pragma once
// Santa hats and candy cane weapons for some of the monsters and people that look human.
#include "christmas.h"

#include <array>
#include <optional>
#include <vector>

namespace target_finder {

enum class HatPlace : uint8_t { None, Head, Body };  // the game draws the head as a part of its own, or the whole body as one

// Rows of monstats.txt.
inline auto GetHatPlace(uint32_t row) -> HatPlace {
	struct Range {
		uint16_t first, last;
		HatPlace place;
	};
	using enum HatPlace;
	static constexpr Range RANGES[] = {
		{ 0, 9, Head },       // skeletons, zombies
		{ 19, 33, Body },     // fallen, brutes, sand raiders
		{ 43, 47, Head },     // corrupt rogues
		{ 53, 62, Body },     // goatmen, fallen shamans
		{ 83, 86, Head },     // panther women
		{ 96, 100, Body },    // mummies
		{ 131, 135, Body },   // vampires
		{ 141, 148, Body },   // fetishes, Cain, Gheed, Akara
		{ 150, 150, Body },   // Kashya
		{ 152, 152, Head },   // rogue scouts
		{ 154, 155, Body },   // Charsi, Warriv
		{ 160, 174, Head },   // rogue archers and lancers, skeleton archers
		{ 175, 178, Body },   // Warriv, Atma, Drognan, Fara
		{ 186, 189, Body },   // blunderbores
		{ 195, 197, Head },   // people of Act 2
		{ 198, 202, Body },   // Greiz, Elzix, Geglash, Jerhyn, Lysander
		{ 203, 203, Head },   // guards of Act 2
		{ 210, 210, Body },   // Meshif
		{ 212, 216, Body },   // bone fetishes
		{ 235, 237, Head },   // zealots
		{ 238, 241, Body },   // cantors
		{ 244, 246, Body },   // Cain
		{ 250, 250, Body },   // the Summoner
		{ 252, 255, Body },   // Asheara, Hratli, Alkor, Ormus
		{ 257, 257, Body },   // Halbu
		{ 264, 265, Body },   // Meshif, Cain
		{ 266, 267, Head },   // Flavie, Blood Raven
		{ 270, 272, Head },   // rogues
		{ 274, 277, Head },   // skeleton mages
		{ 278, 282, Body },   // fetish shamans
		{ 294, 294, Head },   // people of Act 3
		{ 296, 296, Head },
		{ 297, 297, Body },   // Natalya
		{ 331, 331, Head },   // guards and hirelings
		{ 338, 338, Head },
		{ 345, 347, Body },   // council members
		{ 358, 359, Head },   // guards and hirelings
		{ 363, 364, Head },   // skeletons of the necromancer
		{ 365, 365, Body },   // Griswold
		{ 373, 390, Head },   // slingers, guards, skeleton mages
		{ 391, 391, Body },   // hell bovines
		{ 394, 395, Head },   // slingers
		{ 396, 400, Body },   // fetishes with blowpipes
		{ 405, 405, Body },   // Jamella
		{ 407, 407, Body },   // a fetish
		{ 436, 440, Head },   // reanimated horde
		{ 453, 468, Head },   // minions of destruction
		{ 479, 483, Head },   // overseers
		{ 492, 496, Body },   // imps
		{ 506, 510, Head },   // blood lords
		{ 511, 515, Body },   // the people of Harrogath
		{ 520, 520, Body },   // Cain
		{ 522, 523, Head },   // barbarians
		{ 534, 536, Head },
		{ 560, 561, Head },
		{ 575, 579, Head },   // the rows from here on repeat the monsters above for the higher difficulties
		{ 585, 589, Body },
		{ 599, 603, Body },
		{ 610, 617, Head },
		{ 618, 619, Body },
		{ 620, 628, Head },
		{ 642, 647, Body },
		{ 648, 649, Head },
		{ 652, 653, Head },
		{ 656, 664, Body },
		{ 671, 672, Head },
		{ 673, 674, Body },
		{ 682, 684, Head },
		{ 688, 691, Body },
		{ 695, 697, Body },
		{ 698, 698, Head },
		{ 703, 703, Body },
		{ 714, 714, Body },
		{ 721, 730, Head },
		{ 731, 731, Body },
	};
	for (const auto& range : RANGES)
		if (row >= range.first && row <= range.last) return range.place;
	return None;
}

// A picture without the packing. EMPTY marks the pixels that show what is behind.
struct Canvas {
	static constexpr int16_t EMPTY    = -1;
	static constexpr int     MAX_SIZE = 256;

	int                  left = 0, top = 0, width = 0, height = 0;  // from the point where the game draws the picture
	std::vector<int16_t> pixels;

	Canvas(int left, int top, int width, int height)
		: left(left), top(top), width(width), height(height), pixels(static_cast<size_t>(width) * height, EMPTY) {}
	auto At(int x, int y) -> int16_t& { return pixels[static_cast<size_t>(y) * width + x]; }
	auto At(int x, int y) const -> int16_t { return pixels[static_cast<size_t>(y) * width + x]; }
};

// From the bottom row up. A number below 128 comes before so many pixels, 128 ends a row, and the others skip pixels.
inline auto Unpack(const d2::Picture& picture) -> std::optional<Canvas> {
	if (picture.width < 3 || picture.height < 3 || picture.width > Canvas::MAX_SIZE || picture.height > Canvas::MAX_SIZE) return std::nullopt;
	if (picture.flags & 1) return std::nullopt;  // the rows go the other way
	Canvas      canvas(picture.x, picture.y - picture.height + 1, picture.width, picture.height);
	const auto* data = picture.data;
	for (int row = canvas.height - 1; row >= 0; --row, ++data) {
		for (int x = 0; *data != 0x80;) {
			const int  count = *data & 0x7F;
			const bool skip  = *data++ & 0x80;
			if (count == 0 || x + count > canvas.width) return std::nullopt;  // not what this function expects
			if (!skip)
				for (int k = 0; k < count; ++k) canvas.At(x + k, row) = *data++;
			x += count;
		}
	}
	return canvas;
}

inline auto Pack(const Canvas& canvas) -> std::vector<uint8_t> {
	constexpr int        MOST = 127;
	std::vector<uint8_t> bytes(offsetof(d2::Picture, data));
	for (int row = canvas.height - 1; row >= 0; --row) {
		int end = canvas.width;
		while (end > 0 && canvas.At(end - 1, row) == Canvas::EMPTY) --end;
		for (int x = 0; x < end;) {
			const bool empty = canvas.At(x, row) == Canvas::EMPTY;
			int        count = 0;
			while (x + count < end && count < MOST && (canvas.At(x + count, row) == Canvas::EMPTY) == empty) ++count;
			bytes.push_back(static_cast<uint8_t>(empty ? count | 0x80 : count));
			for (int k = 0; !empty && k < count; ++k) bytes.push_back(static_cast<uint8_t>(canvas.At(x + k, row)));
			x += count;
		}
		bytes.push_back(0x80);
	}
	auto& picture  = *reinterpret_cast<d2::Picture*>(bytes.data());
	picture.width  = canvas.width;
	picture.height = canvas.height;
	picture.x      = canvas.left;
	picture.y      = canvas.top + canvas.height - 1;
	picture.size   = static_cast<int32_t>(bytes.size() - offsetof(d2::Picture, data));
	return bytes;
}

// A file with one packed picture, like the game has it in memory: first the file, then the place for the numbers of the
// textures, then the picture. It has pointers to itself, so it can be moved but not copied.
inline auto MakePictureFile(const std::vector<uint8_t>& packed) -> std::vector<uint8_t> {
	constexpr size_t     TEXTURES = sizeof(d2::PictureFile), PICTURE = TEXTURES + sizeof(d2::PictureTextures);
	std::vector<uint8_t> bytes(PICTURE + packed.size());
	auto&                file = *reinterpret_cast<d2::PictureFile*>(bytes.data());
	file.version              = d2::PICTURE_FILE_VERSION;
	file.directions = file.frames = 1;
	file.picture                  = reinterpret_cast<d2::Picture*>(bytes.data() + PICTURE);
	memcpy(file.picture, packed.data(), packed.size());
	file.picture->textures = reinterpret_cast<d2::PictureTextures*>(bytes.data() + TEXTURES);
	return bytes;
}

struct HeadPlace {
	int middle, top, width;  // in pixels from the point where the game draws the picture
};

// Finds the head in a picture: the first rows from the top that are wide enough.
inline auto FindHead(const Canvas& canvas, HatPlace place) -> std::optional<HeadPlace> {
	constexpr int REACH = 14, ROWS = 6;
	// In a whole body only the middle can be the head. The rest are raised arms.
	const int left  = place == HatPlace::Body ? std::max(0, -canvas.left - REACH) : 0;
	const int right = place == HatPlace::Body ? std::min(canvas.width, -canvas.left + REACH) : canvas.width;
	struct Run {
		int first = 0, last = 0;  // the last one is not included
		auto Length() const -> int { return last - first; }
	};
	std::vector<Run> longest(canvas.height);
	for (int row = 0; row < canvas.height; ++row)
		for (int x = left; x < right; ++x) {
			Run run { x, x };
			while (x < right && canvas.At(x, row) != Canvas::EMPTY) run.last = ++x;
			if (run.Length() > longest[row].Length()) longest[row] = run;
		}

	int widest = 0;
	for (int row = 0; row < std::min(canvas.height, 12); ++row) widest = std::max(widest, longest[row].Length());
	const int least = place == HatPlace::Body ? 5 : std::max(3, widest * 2 / 5);  // horns and spikes are thinner
	for (int row = 0; row + 2 < canvas.height; ++row) {
		if (longest[row].Length() < least || longest[row + 2].Length() < least) continue;
		int middles = 0, rows = 0, size = 0;
		for (int k = row; k < std::min(canvas.height, row + ROWS); ++k) {
			const auto& run = longest[k];
			if (run.Length() < least || run.first >= longest[row].last || run.last <= longest[row].first) break;
			middles += run.first + run.last, ++rows;
			size = std::max(size, run.Length());
		}
		return HeadPlace { canvas.left + middles / (2 * rows), canvas.top + row, size };
	}
	return std::nullopt;
}

constexpr int HAT_SHADES = 6;  // of each color, from dark to light

// The numbers of the colors in the hat: first the shades of red, then the shades of white.
using HatColors = std::array<uint8_t, HAT_SHADES * 2>;

// Paints a hat on a head, as part of the picture. `side` is -1 or 1, where the tip falls. `width` is the width of the head.
inline auto PaintHat(const Canvas& original, const HeadPlace& head, int width, int side, const HatColors& colors) -> std::optional<Canvas> {
	const double size = std::clamp(width + 2, 9, 17), half = size / 2, high = size * 0.95;
	const int    reach  = static_cast<int>(size * 1.2) + 2;
	const int    left   = std::min(original.left, head.middle - reach), top = std::min(original.top, head.top - reach);
	const int    right  = std::max(original.left + original.width, head.middle + reach);
	const int    bottom = std::max(original.top + original.height, head.top + 6);
	if (right - left > Canvas::MAX_SIZE || bottom - top > Canvas::MAX_SIZE) return std::nullopt;

	Canvas canvas(left, top, right - left, bottom - top);
	for (int y = 0; y < original.height; ++y)
		for (int x = 0; x < original.width; ++x) canvas.At(original.left - left + x, original.top - top + y) = original.At(x, y);

	const auto shade = [&](bool white, double light) { return colors[(white ? HAT_SHADES : 0) + std::clamp(static_cast<int>(light * HAT_SHADES), 0, HAT_SHADES - 1)]; };
	// The cloth is a row of circles that get smaller along a curve, up from the head and down again at the tip.
	struct Point { double x, y, radius; };
	const auto cloth = [&](double part) {
		return Point { part * part * size * 0.72, -1 - high * (1.75 * part - 1.15 * part * part), (half - 0.6) * std::pow(1 - part, 0.75) + 0.7 };
	};
	const auto  tip = cloth(1);
	const Point ball { tip.x + 0.8, tip.y + 1, size * 0.13 + 0.7 };
	for (int py = 0; py < canvas.height; ++py)
		for (int px = 0; px < canvas.width; ++px) {
			const double x = (px + left - head.middle + 0.5) * side, y = py + top - head.top + 0.5;
			auto&        pixel = canvas.At(px, py);
			// The light comes from the upper left side of the screen.
			const auto light = [&](const Point& point) { return 0.62 - 0.30 * (x - point.x) * side / point.radius - 0.24 * (y - point.y) / point.radius; };
			if (std::hypot(x - ball.x, y - ball.y) <= ball.radius) {
				pixel = shade(true, light(ball) + 0.15);
				continue;
			}
			// The band follows the round front of the head.
			const double across = x / (half + 0.4);
			if (std::abs(across) < 1) {
				const double middle = 0.4 + 1.5 * std::sqrt(1 - across * across), thick = size * 0.13 + 0.35;
				if (std::abs(y - middle) <= thick) {
					pixel = shade(true, 0.78 - 0.22 * across * side - 0.28 * (y - middle) / thick - ((px + py) % 3 == 0 ? 0.12 : 0));
					continue;
				}
			}
			if (y > 0.5) continue;
			double best = 1, bestLight = 0;
			for (double part = 0; part <= 1; part += 0.04) {
				const auto   point    = cloth(part);
				const double distance = std::hypot(x - point.x, y - point.y) / point.radius;
				if (distance > best) continue;
				best      = distance;
				bestLight = light(point) - (part > 0.45 && part < 0.6 ? 0.14 : 0) - (y > -size * 0.2 ? 0.12 : 0);  // a fold, and the shadow over the band
			}
			if (best < 1) pixel = shade(false, bestLight);
		}
	return canvas;
}

// Makes pictures of monsters with a Santa hat, and gives them to the game in the place of its own.
class ChristmasMonsters {
public:
	int part = 50;  // how many of 100 wear a hat

	// The game must have loaded its files.
	void Prepare(const d2::TileApi& game) {
		if (m_tried) return;
		m_tried = true;
		if (!ReadPalette(game, "ACT1", m_palette)) return;
		constexpr uint8_t STRIPES[] = { 44, 8, 31, 10, 255, 10, 255, 10 };  // dark red, then red and white in turns
		for (int i = 1; i < 256; ++i) {
			const int light = (30 * m_palette[i * 3 + 2] + 59 * m_palette[i * 3 + 1] + 11 * m_palette[i * 3]) / 100;
			m_candy[i]      = STRIPES[std::min(light / 18, 7)];
		}
		m_ready = true;
	}

	// The game draws one part of a unit. Returns the colors for it, or null to keep them.
	auto ColorsFor(const d2::Unit* unit, const d2::PictureRequest& request) const -> const uint8_t* {
		const bool weapon = request.component == d2::COMPONENT_RIGHT_HAND || request.component == d2::COMPONENT_LEFT_HAND;
		return weapon && WearsHat(unit) && Scatter(unit->id + 1000) % 2 == 0 ? m_candy : nullptr;
	}

	// Returns an animation file whose only picture is the requested one with a hat, or null if this part gets no hat.
	// `getPicture` returns the picture of the game. The game keeps textures of the pictures, so they are never deleted.
	template <typename GetPicture>
	auto PictureFor(const d2::Unit* unit, const d2::PictureRequest& request, const uint8_t* colors, GetPicture getPicture) -> d2::PictureFile* {
		if (request.file || !WearsHat(unit)) return nullptr;
		const auto place = GetHatPlace(unit->row);
		if (request.component != (place == HatPlace::Head ? d2::COMPONENT_HEAD : d2::COMPONENT_BODY)) return nullptr;

		const int side = GetSide(request.direction, unit->id);
		Key       key {};
		memcpy(key.data(), &request, REQUEST_WORDS * sizeof(uint32_t));
		key[REQUEST_WORDS]     = request.direction;
		key[REQUEST_WORDS + 1] = static_cast<uint32_t>(side);
		key[REQUEST_WORDS + 2] = colors ? static_cast<uint32_t>(Hash(colors, 256)) : 0;
		if (const auto known = m_known.find(key); known != m_known.end()) return known->second;

		const auto* picture = getPicture();
		if (!picture) return nullptr;  // not loaded yet
		if (m_known.size() >= MAX_KNOWN) m_known.clear();
		return m_known[key] = Make(*picture, { unit->row, request.componentCode, request.armorCode }, place, side, colors);
	}

private:
	static constexpr size_t REQUEST_WORDS = offsetof(d2::PictureRequest, file) / sizeof(uint32_t);
	static constexpr size_t MAX_KNOWN = 50000, MAX_BYTES = 48 << 20;
	using Key = std::array<uint32_t, REQUEST_WORDS + 3>;

	bool    m_tried = false, m_ready = false;
	uint8_t m_palette[768] {}, m_candy[256] {};

	std::map<Key, d2::PictureFile*>          m_known;
	std::map<uint64_t, std::vector<uint8_t>> m_files;   // by the hash of the picture
	std::map<std::array<uint32_t, 3>, int>   m_widths;  // of the heads, so that a hat keeps its size while the monster moves
	size_t                                   m_bytes = 0;

	static auto Hash(const uint8_t* bytes, size_t size) -> uint64_t {
		uint64_t hash = 0xCBF29CE484222325;
		for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001B3;
		return hash;
	}

	auto WearsHat(const d2::Unit* unit) const -> bool {
		return m_ready && unit && unit->type == d2::UNIT_MONSTER && unit->mode != d2::MONSTER_DYING && unit->mode != d2::MONSTER_DEAD
			&& static_cast<int>(Scatter(unit->id) % 100) < part && GetHatPlace(unit->row) != HatPlace::None;
	}

	// The tip falls behind the monster. The direction goes from 0 to 63: 0 is down, 16 left, 32 up and 48 right.
	static auto GetSide(uint32_t direction, uint32_t id) -> int {
		const uint32_t eighth = (direction + 4) / 8 % 8;
		if (eighth % 4 == 0) return Scatter(id) >> 16 & 1 ? 1 : -1;
		return eighth < 4 ? 1 : -1;
	}

	// The game changes the colors of some monsters. Finds the numbers that become red and white after that.
	auto GetHatColors(const uint8_t* colors) const -> HatColors {
		constexpr uint8_t WANTED[] = { 1, 44, 54, 62, 8, 10, 19, 195, 208, 30, 31, 255 };
		HatColors         result {};
		for (size_t i = 0; i < result.size(); ++i) {
			result[i] = WANTED[i];
			int nearest = INT_MAX;
			for (int k = 1; colors && k < 256; ++k) {
				if (colors[k] >= 225 && colors[k] != 255) continue;  // not the same in every act
				int distance = 0;
				for (int channel = 0; channel < 3; ++channel) {
					const int difference = m_palette[colors[k] * 3 + channel] - m_palette[WANTED[i] * 3 + channel];
					distance += difference * difference;
				}
				if (distance < nearest) nearest = distance, result[i] = static_cast<uint8_t>(k);
			}
		}
		return result;
	}

	auto Make(const d2::Picture& picture, const std::array<uint32_t, 3>& look, HatPlace place, int side, const uint8_t* colors) -> d2::PictureFile* {
		const auto canvas = Unpack(picture);
		const auto head   = canvas ? FindHead(*canvas, place) : std::nullopt;
		if (!head) return nullptr;
		auto width = m_widths.find(look);
		if (width == m_widths.end()) {
			if (m_bytes >= MAX_BYTES) return nullptr;  // new kinds of monsters get no hats, instead of hats that come and go
			width = m_widths.emplace(look, head->width).first;
		}
		const auto painted = PaintHat(*canvas, *head, width->second, side, GetHatColors(colors));
		if (!painted) return nullptr;

		const auto packed        = Pack(*painted);
		const auto [found, isNew] = m_files.try_emplace(Hash(packed.data(), packed.size()));
		auto& bytes               = found->second;
		if (isNew) {
			bytes = MakePictureFile(packed);
			m_bytes += bytes.size();
		}
		return reinterpret_cast<d2::PictureFile*>(bytes.data());
	}
};

}
