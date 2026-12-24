#pragma once
// Draws icons for the places and the good items on the automap, and says the name of the one under the mouse.
#include "arrow.h"
#include "icon_data.h"

#include <map>
#include <string>
#include <vector>

namespace target_finder {

struct Icon {
	const char* const* rows;
	int                size;
	int                color, shade;  // the shade is for the darker pixels
};

constexpr int MAP_ICON = std::size(ICON_QUEST), TAB_ICON = std::size(ICON_TAB_MAP);

// By Target::Kind, with the colors of COLOR_BY_KIND.
constexpr Icon PLACE_ICONS[] = {
	{ ICON_QUEST, MAP_ICON, 155, 143 },
	{ ICON_EXIT, MAP_ICON, 111, 90 },
	{ ICON_WAYPOINT, MAP_ICON, 153, 147 },
	{ ICON_BOSS, MAP_ICON, 98, 80 },
	{ ICON_CHEST, MAP_ICON, 129, 122 },
	{ ICON_MARK, MAP_ICON, 32, 217 },
};

// Calls line(x1, y1, x2, y2, color) for each run of equal pixels.
template <typename Line>
void TraceIcon(const Icon& icon, int left, int top, Line line) {
	for (int y = 0; y < icon.size; ++y) {
		for (int x = 0, end = 0; x < icon.size; x = end) {
			for (end = x + 1; end < icon.size && icon.rows[y][end] == icon.rows[y][x]; ++end) {}
			if (icon.rows[y][x] != '.') line(left + x, top + y, left + end - 1, top + y, icon.rows[y][x] == '#' ? icon.color : icon.shade);
		}
	}
}

// The icon has to fit on the screen.
inline void DrawIcon(const d2::DrawApi& draw, const Icon& icon, int left, int top) {
	TraceIcon(icon, left, top, [&](int x1, int y1, int x2, int y2, int color) { draw.line(x1, y1, x2, y2, color, 0xFF); });
}

struct MapIcon {
	Icon         icon;
	Point        place;  // in pixels of the world
	std::wstring name;
};

constexpr int BADGE_WIDTHS[] = { 3, 5, 6, 7, 8, 8, 9, 9, 9, 9 };  // half of each row of the dark disc, from the top to the middle
constexpr int BADGE_RADIUS   = std::size(BADGE_WIDTHS) - 1;

inline void DrawBadge(const d2::DrawApi& draw, const Icon& icon, Point middle) {
	for (int y = -BADGE_RADIUS; y <= BADGE_RADIUS; ++y) {
		const int row  = BADGE_RADIUS - std::abs(y);
		const int half = BADGE_WIDTHS[row], inner = row == 0 ? 0 : BADGE_WIDTHS[row - 1];
		draw.line(middle.x - half, middle.y + y, middle.x + half, middle.y + y, OUTLINE, 0xFF);
		const int rim = std::min(inner + 1, half);  // the ring has no holes where the disc gets wider
		draw.line(middle.x - half, middle.y + y, middle.x - (row == 0 ? 0 : rim), middle.y + y, icon.shade, 0xFF);
		draw.line(middle.x + (row == 0 ? 0 : rim), middle.y + y, middle.x + half, middle.y + y, icon.shade, 0xFF);
	}
	DrawIcon(draw, icon, middle.x - icon.size / 2, middle.y - icon.size / 2);
}

// The first icons win: two of the same kind that are close, like both sides of an exit, become one.
inline void DrawMapIcons(const d2::DrawApi& draw, const std::vector<MapIcon>& icons) {
	if (*draw.automapOn == 0 || *draw.automapScale <= 0) return;
	constexpr int CLOSE = 10;
	const RECT    area { std::max(draw.automapArea->left, 0L), std::max(draw.automapArea->top, 0L), std::min<LONG>(draw.automapArea->right, *draw.screenWidth - 1),
		   std::min<LONG>(draw.automapArea->bottom, *draw.screenHeight - 1) };
	struct Drawn {
		const MapIcon* icon;
		Point          middle;
	};
	std::vector<Drawn> drawn;
	for (const auto& icon : icons) {
		const Point middle = WorldToAutomap(draw, icon.place);
		if (middle.x - BADGE_RADIUS < area.left || middle.x + BADGE_RADIUS > area.right || middle.y - BADGE_RADIUS < area.top || middle.y + BADGE_RADIUS > area.bottom) continue;
		const bool repeated = std::any_of(drawn.begin(), drawn.end(), [&](const Drawn& other) {
			return other.icon->icon.rows == icon.icon.rows && std::abs(other.middle.x - middle.x) <= CLOSE && std::abs(other.middle.y - middle.y) <= CLOSE;
		});
		if (!repeated) drawn.push_back({ &icon, middle });
	}
	for (const auto& one : drawn) DrawBadge(draw, one.icon->icon, one.middle);
	for (auto one = drawn.rbegin(); one != drawn.rend(); ++one) {  // the last one is on top
		const int x = *draw.mouseX - one->middle.x, y = *draw.mouseY - one->middle.y;
		if (x * x + y * y > BADGE_RADIUS * BADGE_RADIUS) continue;
		if (!one->icon->name.empty()) Painter(draw).Label(one->icon->name.c_str(), { one->middle.x, one->middle.y - BADGE_RADIUS - 4 });
		break;
	}
}

// Remembers the places of the areas that the player revealed or searched in this game.
class MapPlaces {
public:
	bool enabled = true;

	void Forget() { m_places.clear(); }
	void Remember(uint32_t level, const std::vector<Target>& targets) { m_places[level] = targets; }

	// Areas that share the automap with the current one, such as the fields of an act, show their icons too.
	auto Icons(const d2::Api& game, uint32_t level) const -> std::vector<MapIcon> {
		std::vector<MapIcon> icons;
		const auto           add = [&](const std::vector<Target>& targets) {
			for (const auto& target : targets) icons.push_back({ PLACE_ICONS[target.kind], WorldToPixels(target.x, target.y), target.name });
		};
		const auto* current = game.getLayerInfo(level);
		if (!enabled || !current) return icons;
		if (const auto found = m_places.find(level); found != m_places.end()) add(found->second);
		const uint32_t layer = current->layer;
		for (const auto& [other, targets] : m_places) {
			const auto* info = other == level ? nullptr : game.getLayerInfo(other);
			if (info && info->layer == layer) add(targets);
		}
		return icons;
	}

private:
	std::map<uint32_t, std::vector<Target>> m_places;  // by area
};

}
