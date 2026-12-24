#pragma once
// Lists the places of the current area that the player may want to reach.
#include "loaded_room.h"
#include "walk.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <vector>

namespace target_finder {

struct Target {
	enum Kind { Quest, Exit, Waypoint, Boss, Chest, Mark } kind;  // also the order in which the key goes through them
	int      x, y;                                          // in subtiles
	uint32_t level;                                         // for exits, the area on the other side
	wchar_t  name[48];
};

struct Portal {  // an object that leads to another area
	uint32_t id, from, to;
};

constexpr Portal PORTALS[] = {
	{ 298, 54, 74 },    // from the palace cellar to the Arcane Sanctuary
	{ 563, 131, 132 },  // from the Throne of Destruction to the Worldstone Chamber
};

struct NamedObject {
	uint32_t       id;  // the row of objects.txt
	Target::Kind   kind;
	const wchar_t* name;
};

constexpr NamedObject OBJECTS[] = {
	{ 8, Target::Quest, L"Tower Tome" },
	{ 17, Target::Quest, L"Cairn Stones" },
	{ 26, Target::Quest, L"Cain's Gibbet" },
	{ 30, Target::Quest, L"Tree of Inifuss" },
	{ 108, Target::Quest, L"Horadric Malus" },
	{ 149, Target::Quest, L"Tainted Sun Altar" },
	{ 152, Target::Quest, L"Horadric Orifice" },
	{ 193, Target::Quest, L"Lam Esen's Tome" },
	{ 252, Target::Quest, L"Gidbinn Altar" },
	{ 268, Target::Quest, L"Wirt's Body" },
	{ 354, Target::Quest, L"Horadric Cube" },
	{ 355, Target::Quest, L"Horadric Scroll" },
	{ 356, Target::Quest, L"Staff of Kings" },
	{ 357, Target::Quest, L"Horazon's Journal" },
	{ 367, Target::Quest, L"Sewer Lever" },
	{ 376, Target::Quest, L"Hellforge" },
	{ 392, Target::Quest, L"Diablo Seal" },
	{ 393, Target::Quest, L"Diablo Seal" },
	{ 394, Target::Quest, L"Diablo Seal" },
	{ 395, Target::Quest, L"Diablo Seal" },
	{ 396, Target::Quest, L"Diablo Seal" },
	{ 404, Target::Quest, L"Compelling Orb" },
	{ 405, Target::Quest, L"Khalim's Heart" },
	{ 406, Target::Quest, L"Khalim's Brain" },
	{ 407, Target::Quest, L"Khalim's Eye" },
	{ 473, Target::Quest, L"Caged Barbarians" },
	{ 546, Target::Quest, L"Altar of the Heavens" },
	{ 558, Target::Quest, L"Frozen Anya" },
	{ 397, Target::Chest, L"Special Chest" },
	{ 455, Target::Chest, L"Special Chest" },
};

// Andariel, Duriel, Radament, Mephisto, Diablo, the Summoner, Izual, Blood Raven, Nihlathak and Baal in monstats.txt.
constexpr uint32_t BOSSES[] = { 156, 211, 229, 242, 243, 250, 256, 267, 526, 544 };
constexpr uint32_t BLOOD_RAVEN = 267, BLOOD_RAVEN_PLACE = 5;  // the map places Blood Raven with a row of monplace.txt

constexpr int SAME_EXIT_DISTANCE = 25;  // a wide door has more than one exit preset, in subtiles
constexpr int MIN_PASSAGE        = 2;   // the narrowest passage between two outdoor areas, in subtiles

inline void SetName(Target& target, const wchar_t* name) {
	wcsncpy(target.name, name ? name : L"", std::size(target.name) - 1);
	target.name[std::size(target.name) - 1] = 0;
}

template <typename T>
inline auto ReadField(const uint8_t* row, size_t offset) -> T {
	T value;
	memcpy(&value, row + offset, sizeof(value));
	return value;
}

inline void SetLevelName(const d2::Api& game, Target& target) {
	const auto* row = game.getLevelRow(target.level);
	wchar_t     name[40] {};
	if (row) memcpy(name, row + d2::LEVEL_NAME_FIELD, sizeof(name) - sizeof(wchar_t));
	SetName(target, name[0] ? name : L"Exit");
}

inline auto FindBoss(const d2::Api& game, uint32_t preset, Target& target) -> bool {
	const auto* tables = *game.tables;
	if (!tables) return false;
	const auto monsters = ReadField<uint32_t>(tables, d2::MONSTER_COUNT);
	const auto uniques  = ReadField<uint32_t>(tables, d2::SUPER_UNIQUE_COUNT);
	if (preset == monsters + uniques + BLOOD_RAVEN_PLACE) preset = BLOOD_RAVEN;
	uint16_t name = 0;
	if (preset < monsters) {
		if (std::find(std::begin(BOSSES), std::end(BOSSES), preset) == std::end(BOSSES)) return false;
		name = ReadField<uint16_t>(ReadField<const uint8_t*>(tables, d2::MONSTERS) + preset * d2::MONSTER_SIZE, d2::MONSTER_TITLE);
	} else if (preset - monsters < uniques) {
		name = ReadField<uint16_t>(ReadField<const uint8_t*>(tables, d2::SUPER_UNIQUES) + (preset - monsters) * d2::SUPER_UNIQUE_SIZE, d2::SUPER_UNIQUE_TITLE);
	} else {
		return false;
	}
	target.kind = Target::Boss;
	SetName(target, game.getString(name));
	return true;
}

inline auto FindObject(const d2::Api& game, const d2::Room2& room, uint32_t id, Target& target) -> bool {
	if (id >= d2::OBJECT_COUNT) return false;
	for (const auto& portal : PORTALS) {
		if (portal.id != id || portal.from != room.level->number) continue;
		target.kind  = Target::Exit;
		target.level = portal.to;
		SetLevelName(game, target);
		return true;
	}
	if (game.getObjectRow(id)[d2::OBJECT_ACTION_FIELD] == d2::ACTION_WAYPOINT) {
		target.kind = Target::Waypoint;
		SetName(target, L"Waypoint");
		return true;
	}
	for (const auto& object : OBJECTS) {
		if (object.id != id) continue;
		target.kind = object.kind;
		SetName(target, object.name);
		return true;
	}
	return false;
}

inline auto FindExit(const d2::Api& game, const d2::Room2& room, uint32_t warp, Target& target) -> bool {
	for (const auto* exit = room.exits; exit; exit = exit->next) {
		if (!exit->warp || *exit->warp != warp || !exit->target || !exit->target->level) continue;
		if (exit->target->level == room.level) return false;
		target.kind  = Target::Exit;
		target.level = exit->target->level->number;
		SetLevelName(game, target);
		return true;
	}
	return false;
}

inline void CollectPresets(const d2::Api& game, const d2::Room2& room, std::vector<Target>& targets) {
	for (const auto* preset = room.presets; preset; preset = preset->next) {
		Target target {};
		target.x = room.x * 5 + static_cast<int>(preset->x);
		target.y = room.y * 5 + static_cast<int>(preset->y);
		if (preset->type == d2::PRESET_EXIT ? !FindExit(game, room, preset->id, target)
			: preset->type == d2::PRESET_OBJECT ? !FindObject(game, room, preset->id, target)
			: preset->type == d2::PRESET_MONSTER ? !FindBoss(game, preset->id, target)
			: true) continue;
		const bool repeated = std::any_of(targets.begin(), targets.end(), [&](const Target& other) {
			return target.kind == Target::Exit && other.kind == Target::Exit && other.level == target.level
				&& std::abs(other.x - target.x) + std::abs(other.y - target.y) < SAME_EXIT_DISTANCE;
		});
		if (!repeated) targets.push_back(target);
	}
}

struct Passage {  // an open stretch of the border with another area
	int length = 0, x = 0, y = 0;
};

inline auto CanWalk(const d2::Collision& map, int x, int y) -> bool {
	if (x < map.x || y < map.y || x >= map.x + map.width || y >= map.y + map.height) return false;
	return (map.flags[(y - map.y) * map.width + x - map.x] & d2::BLOCKS_WALKING) == 0;
}

// Outdoor areas touch each other. The way through is where both sides of the border are open.
inline auto FindPassage(const d2::Collision& here, const d2::Collision& there) -> Passage {
	Passage    best;
	const auto scan = [&](int x, int y, int stepX, int stepY, int length, int outX, int outY) {
		int open = 0;
		for (int i = 0; i < length; ++i, x += stepX, y += stepY) {
			open = CanWalk(here, x, y) && CanWalk(there, x + outX, y + outY) ? open + 1 : 0;
			if (open > best.length) best = { open, x - stepX * (open / 2), y - stepY * (open / 2) };
		}
	};
	const int right = here.x + here.width - 1, bottom = here.y + here.height - 1;
	if (there.x == right + 1) scan(right, here.y, 0, 1, here.height, 1, 0);
	if (there.x + there.width == here.x) scan(here.x, here.y, 0, 1, here.height, -1, 0);
	if (there.y == bottom + 1) scan(here.x, bottom, 1, 0, here.width, 0, 1);
	if (there.y + there.height == here.y) scan(here.x, here.y, 1, 0, here.width, 0, -1);
	return best;
}

struct Border {
	uint32_t level;
	Passage  widest;
};

inline void CollectPassages(const d2::Api& game, const d2::Room2& room, std::vector<Border>& borders) {
	if (!room.neighbors) return;
	for (uint32_t i = 0; i < room.neighborCount; ++i) {
		auto* neighbor = room.neighbors[i];
		if (!neighbor || !neighbor->level || neighbor->level == room.level) continue;
		const LoadedRoom loaded(game, *neighbor);
		const auto*      here  = room.room1 ? room.room1->collision : nullptr;
		const auto*      there = neighbor->room1 ? neighbor->room1->collision : nullptr;
		if (!here || !here->flags || !there || !there->flags) continue;
		const auto passage = FindPassage(*here, *there);
		if (passage.length < MIN_PASSAGE) continue;
		const auto number = neighbor->level->number;
		auto border = std::find_if(borders.begin(), borders.end(), [&](const Border& other) { return other.level == number; });
		if (border == borders.end()) borders.push_back({ number, passage });
		else if (passage.length > border->widest.length) border->widest = passage;
	}
}

// Must run on the game's main thread, between two game steps. Returns the targets in the order of the key.
// It also fills the map of the area, because both need every room loaded.
inline auto CollectTargets(const d2::Api& game, const d2::Level& level, int playerX, int playerY, WalkMap& map) -> std::vector<Target> {
	std::vector<Target> targets;
	std::vector<Border> borders;
	map.Clear();
	for (auto* room = level.firstRoom; room; room = room->next) {
		const LoadedRoom loaded(game, *room);
		if (!room->room1) continue;
		CollectPresets(game, *room, targets);
		if (room->room1->collision) map.Add(*room->room1->collision);
		CollectPassages(game, *room, borders);
	}
	map.Finish();
	for (const auto& border : borders) {
		Target target { Target::Exit, border.widest.x, border.widest.y, border.level, {} };
		SetLevelName(game, target);
		targets.push_back(target);
	}
	const auto distance = [&](const Target& target) {
		const int64_t x = target.x - playerX, y = target.y - playerY;
		return x * x + y * y;
	};
	std::stable_sort(targets.begin(), targets.end(), [&](const Target& a, const Target& b) {
		return a.kind != b.kind ? a.kind < b.kind : distance(a) < distance(b);
	});
	return targets;
}

}
