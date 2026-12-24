#pragma once
// Reveals the whole automap of the area where the player is.
#include "loaded_room.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace target_finder {

struct RevealResult {
	enum Status { Done, NotReady, Network } status = NotReady;
	uint32_t level = 0;
	int      rooms = 0, objects = 0, waypointTiles = 0;
};

// The game uses the same formula to place an object on the automap.
inline auto AutomapPosition(int x, int y) -> POINT { return { (x - y) * 16 / 10 + 1, (x + y) * 8 / 10 - 3 }; }

constexpr uint16_t WAYPOINT_ICON = 307;
// The parchment map draws its ground with these icons, which the original map never shows.
constexpr uint16_t GROUND_ICONS[] = { 19, 189, 222, 260 };

inline auto IsGround(uint16_t icon) -> bool { return std::find(std::begin(GROUND_ICONS), std::end(GROUND_ICONS), icon) != std::end(GROUND_ICONS); }

// Finds a cell in the order that the game uses: first y, then x.
inline auto FindCell(d2::AutomapCell* cell, int x, int y) -> d2::AutomapCell* {
	while (cell) {
		const int order = y != cell->y ? y - cell->y : x - cell->x;
		if (order == 0) return cell;
		cell = cell->children[order > 0];
	}
	return nullptr;
}

// A place can have several floor tiles, one over the other, such as grass and a waypoint. The game keeps only the icon
// of the first one. So any other icon takes the place of the plain ground.
inline void AddTileCell(const d2::Api& game, d2::AutomapCell* cell, d2::AutomapCell** tree) {
	if (!IsGround(cell->icon)) {
		if (auto* old = FindCell(*tree, cell->x, cell->y); old && IsGround(old->icon)) {
			old->icon = cell->icon;
			return;
		}
	}
	game.addCell(cell, tree);
}

inline auto HasIconNear(const d2::AutomapCell* cell, uint16_t icon, POINT place) -> bool {
	if (!cell) return false;
	if (cell->icon == icon && std::abs(cell->x - place.x) <= 24 && std::abs(cell->y - place.y) <= 16) return true;
	return HasIconNear(cell->children[0], icon, place) || HasIconNear(cell->children[1], icon, place);
}

inline auto AddObjectIcon(const d2::Api& game, d2::AutomapLayer& layer, uint32_t icon, POINT place) -> bool {
	auto* cell = game.newCell();
	if (!cell) return false;
	cell->icon = static_cast<uint16_t>(icon);
	cell->x    = static_cast<int16_t>(place.x);
	cell->y    = static_cast<int16_t>(place.y);
	game.addCell(cell, &layer.objects);
	return true;
}

// Objects become real only near the player, so their icons come from the plan of the room.
// Most waypoints have no icon of their own, because it comes from their floor tile. This only collects those.
inline auto RevealObjects(const d2::Api& game, const d2::Room2& room, d2::AutomapLayer& layer, std::vector<POINT>& waypoints) -> int {
	int count = 0;
	for (const auto* preset = room.presets; preset; preset = preset->next) {
		if (preset->type != d2::PRESET_OBJECT || preset->id >= d2::OBJECT_COUNT) continue;
		if (preset->id == 267 || preset->id == 366) continue;  // the stash and a portal, which the game shows only in some cases
		const auto* row   = game.getObjectRow(preset->id);
		const auto  icon  = *reinterpret_cast<const uint32_t*>(row + d2::OBJECT_AUTOMAP_FIELD);
		const auto  place = AutomapPosition(room.x * 5 + static_cast<int>(preset->x), room.y * 5 + static_cast<int>(preset->y));
		if (icon != 0) count += AddObjectIcon(game, layer, icon, place);
		else if (row[d2::OBJECT_ACTION_FIELD] == d2::ACTION_WAYPOINT) waypoints.push_back(place);
	}
	return count;
}

// Right after a change of area the game may still show the map of the previous one.
inline auto IsAreaReady(const d2::Api& game, const d2::Level& level) -> bool {
	const auto* layer = *game.layer;
	const auto* info  = layer && *game.act ? game.getLayerInfo(level.number) : nullptr;
	return level.firstRoom && info && info->layer == layer->number;
}

// Must run on the game's main thread, between two game steps.
inline auto RevealCurrentLevel(const d2::Api& game) -> RevealResult {
	RevealResult result;
	if (*game.mode > d2::LAST_OFFLINE_MODE) return { RevealResult::Network };
	auto* player = game.getPlayer();
	auto* room1  = player ? game.getUnitRoom(player) : nullptr;
	auto* room2  = room1 ? room1->room2 : nullptr;
	auto* level  = room2 ? room2->level : nullptr;
	auto* layer  = *game.layer;
	if (!level || !IsAreaReady(game, *level)) return result;

	std::vector<POINT> waypoints;
	for (auto* room = level->firstRoom; room; room = room->next) {
		const LoadedRoom loaded(game, *room);
		if (!room->room1) continue;
		game.revealRoom(room->room1, 1, layer);
		result.objects += RevealObjects(game, *room, *layer, waypoints);
		++result.rooms;
	}
	for (const auto place : waypoints) {
		const bool shown = HasIconNear(layer->floors, WAYPOINT_ICON, place);
		if (!shown) result.objects += AddObjectIcon(game, *layer, WAYPOINT_ICON, place);
		result.waypointTiles += shown;
	}
	result.status = RevealResult::Done;
	result.level  = level->number;
	return result;
}

}
