#pragma once
// Santa hats and candy cane weapons for some of the monsters and people that look human.
#include "christmas.h"

#include <optional>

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

struct HeadPlace {
	int middle, top, width;  // in pixels from the point where the game draws the picture
};

// Finds the head in a picture: the first rows from the top that are wide enough.
inline auto FindHead(const d2::Picture& picture, HatPlace place) -> std::optional<HeadPlace> {
	constexpr int MAX_SIZE = 256, REACH = 14, ROWS = 6;
	const int     width = picture.width, height = picture.height;
	if (width < 3 || height < 3 || width > MAX_SIZE || height > MAX_SIZE || picture.flags & 1) return std::nullopt;  // bit 1: the rows go the other way

	// In a whole body only the middle can be the head. The rest are raised arms.
	const int left  = place == HatPlace::Body ? std::max(0, -picture.x - REACH) : 0;
	const int right = place == HatPlace::Body ? std::min(width, -picture.x + REACH) : width;
	struct Run {
		int first = 0, last = 0;  // the last one is not included
		auto Length() const -> int { return last - first; }
	};
	static Run longest[MAX_SIZE];
	// From the bottom row up. A number below 128 comes before so many pixels, 128 ends a row, and the others skip pixels.
	const auto* data = picture.data;
	for (int row = height - 1; row >= 0; --row) {
		Run current;
		longest[row] = {};
		const auto close = [&] {
			const Run part { std::max(current.first, left), std::min(current.last, right) };
			if (part.Length() > longest[row].Length()) longest[row] = part;
		};
		for (int x = 0; *data != 0x80;) {
			const int count = *data & 0x7F;
			if (count == 0 || x + count > width) return std::nullopt;  // not what this function expects
			if (*data++ & 0x80) {
				close();
				x += count;
				current = { x, x };
			} else {
				x += count, data += count;
				current.last = x;
			}
		}
		++data;
		close();
	}

	int widest = 0;
	for (int row = 0; row < std::min(height, 12); ++row) widest = std::max(widest, longest[row].Length());
	const int least = place == HatPlace::Body ? 5 : std::max(3, widest * 2 / 5);  // horns and spikes are thinner
	for (int row = 0; row + 2 < height; ++row) {
		if (longest[row].Length() < least || longest[row + 2].Length() < least) continue;
		int middles = 0, rows = 0, size = 0;
		for (int k = row; k < std::min(height, row + ROWS); ++k) {
			const auto& run = longest[k];
			if (run.Length() < least || run.first >= longest[row].last || run.last <= longest[row].first) break;
			middles += run.first + run.last, ++rows;
			size = std::max(size, run.Length());
		}
		return HeadPlace { picture.x + middles / (2 * rows), picture.y - height + 1 + row, size };
	}
	return std::nullopt;
}

// `light` goes from 0 to 255, like the light of the place.
inline void DrawHat(const d2::DrawApi& draw, int middle, int top, int headWidth, bool toLeft, int light) {
	// Colors of the palette that are the same in every act, from dark to light.
	constexpr int RED[] = { 1, 44, 54, 62, 8, 10 }, SHADE[] = { 34, 1, 44, 49, 5, 8 }, WHITE[] = { 19, 195, 208, 30, 31, 255 };
	const int     level = std::clamp(light * 6 / 256, 0, 5);
	const auto    row   = [&](int x1, int x2, int y, int color) {  // the pixel x2 is not included
		x1 = std::max(x1, 0), x2 = std::min(x2, *draw.screenWidth - 1);
		if (x1 < x2 && y >= 0 && y < *draw.screenHeight - PANEL_HEIGHT) draw.line(x1, y, x2, y, color, 0xFF);
	};
	const int width = std::clamp(headWidth + 2, 8, 16), height = width * 3 / 4, side = toLeft ? -1 : 1;
	const int left = middle - width / 2, bottom = top + 1;
	for (int k = 0; k < height; ++k) {  // from the band up, narrower and more to the side
		const double part  = static_cast<double>(k) / height;
		const int    half  = std::max(1, static_cast<int>(std::lround((width / 2.0 - 1) * (1 - part))));
		const int    shift = static_cast<int>(std::lround(part * part * width * 0.45)) * side;
		const int    y     = bottom - 2 - k;
		row(middle + shift - half, middle + shift + half, y, RED[level]);
		row(middle + shift + (toLeft ? half - 1 : -half), middle + shift + (toLeft ? half : 1 - half), y, SHADE[level]);
	}
	for (int k = 0; k < 3; ++k) row(left + (k != 1 ? 1 : 0), left + width - (k != 1 ? 1 : 0), bottom - 1 + k, WHITE[k == 2 ? std::max(level - 1, 0) : level]);
	const int ball = middle + static_cast<int>(std::lround(width * 0.55)) * side, size = width >= 12 ? 4 : 3;
	for (int k = 0; k < size; ++k) {
		const bool edge = size == 4 && (k == 0 || k == size - 1);
		row(ball - size / 2 + edge, ball - size / 2 + size - edge, bottom - 1 - height + k, WHITE[level]);
	}
}

class ChristmasMonsters {
public:
	int part = 50;  // how many of 100 wear a hat

	// The game must have loaded its files.
	void Prepare(const d2::TileApi& game) {
		if (m_tried) return;
		m_tried = true;
		uint8_t palette[768];
		if (!ReadPalette(game, "ACT1", palette)) return;
		constexpr uint8_t STRIPES[] = { 44, 8, 31, 10, 255, 10, 255, 10 };  // dark red, then red and white in turns
		for (int i = 1; i < 256; ++i) {
			const int light = (30 * palette[i * 3 + 2] + 59 * palette[i * 3 + 1] + 11 * palette[i * 3]) / 100;
			m_candy[i]      = STRIPES[std::min(light / 18, 7)];
		}
		m_ready = true;
	}

	// The game draws one part of a unit. Returns the colors for it, or null to keep them.
	auto ColorsFor(const d2::Unit* unit, const d2::PictureRequest& request) const -> const uint8_t* {
		const bool weapon = request.component == d2::COMPONENT_RIGHT_HAND || request.component == d2::COMPONENT_LEFT_HAND;
		return m_ready && weapon && WearsHat(unit) && Scatter(unit->id + 1000) % 2 == 0 ? m_candy : nullptr;
	}

	// The game has drawn that part at x, y. Returns true if the unit got a hat.
	auto AfterDrawing(const d2::DrawApi& draw, const d2::Unit* unit, const d2::PictureRequest& request, int x, int y, uint32_t light) const -> bool {
		if (!request.picture || !WearsHat(unit)) return false;
		const auto place = GetHatPlace(unit->row);
		if (request.component != (place == HatPlace::Head ? d2::COMPONENT_HEAD : d2::COMPONENT_BODY)) return false;
		const auto head = FindHead(*request.picture, place);
		if (head) DrawHat(draw, x + head->middle, y + head->top, head->width, Scatter(unit->id) >> 16 & 1, light & 0xFF);
		return head.has_value();
	}

private:
	bool    m_tried = false, m_ready = false;
	uint8_t m_candy[256] {};

	auto WearsHat(const d2::Unit* unit) const -> bool {
		return unit && unit->type == d2::UNIT_MONSTER && unit->mode != d2::MONSTER_DYING && unit->mode != d2::MONSTER_DEAD
			&& static_cast<int>(Scatter(unit->id) % 100) < part && GetHatPlace(unit->row) != HatPlace::None;
	}
};

}
