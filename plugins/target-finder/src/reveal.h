#pragma once
// Reveals the whole automap of the area where the player is.
#include "game.h"

namespace target_finder {

struct RevealResult {
	enum Status { Done, NotReady, Network } status = NotReady;
	uint32_t level = 0;
	int      rooms = 0, objects = 0;
};

// The game uses the same formula to place an object on the automap.
inline auto AutomapPosition(int x, int y) -> POINT { return { (x - y) * 16 / 10 + 1, (x + y) * 8 / 10 - 3 }; }

// Objects become real only near the player, so their icons come from the plan of the room.
inline auto RevealObjects(const d2::Api& game, const d2::Room2& room, d2::AutomapLayer& layer) -> int {
	int count = 0;
	for (const auto* preset = room.presets; preset; preset = preset->next) {
		if (preset->type != d2::PRESET_OBJECT || preset->id >= d2::OBJECT_COUNT) continue;
		if (preset->id == 267 || preset->id == 366) continue;  // the stash and a portal, which the game shows only in some cases
		const auto icon = *reinterpret_cast<const uint32_t*>(game.getObjectRow(preset->id) + d2::OBJECT_AUTOMAP_FIELD);
		if (icon == 0) continue;
		const auto position = AutomapPosition(room.x * 5 + static_cast<int>(preset->x), room.y * 5 + static_cast<int>(preset->y));
		auto*      cell     = game.newCell();
		if (!cell) return count;
		cell->icon = static_cast<uint16_t>(icon);
		cell->x    = static_cast<int16_t>(position.x);
		cell->y    = static_cast<int16_t>(position.y);
		game.addCell(cell, &layer.objects);
		++count;
	}
	return count;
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
	auto* act    = *game.act;
	if (!level || !level->firstRoom || !layer || !act) return result;
	// Right after a change of area the game may still show the map of the previous one.
	const auto* info = game.getLayerInfo(level->number);
	if (!info || info->layer != layer->number) return result;

	for (auto* room = level->firstRoom; room; room = room->next) {
		const bool load = room->room1 == nullptr;
		if (load) game.addRoom(act, level->number, room->x, room->y, nullptr);
		if (room->room1) {
			game.revealRoom(room->room1, 1, layer);
			result.objects += RevealObjects(game, *room, *layer);
			++result.rooms;
		}
		if (load) game.removeRoom(act, level->number, room->x, room->y, nullptr);
	}
	result.status = RevealResult::Done;
	result.level  = level->number;
	return result;
}

}
