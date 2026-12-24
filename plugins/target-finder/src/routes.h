#pragma once
// Finds the way from one area to another area of the same act.
#include "targets.h"

#include <array>

namespace target_finder {

constexpr uint32_t LEVEL_COUNT = 137;

struct Link {
	uint8_t from, to;  // rows of levels.txt
};

// Every pair of areas that can touch or share a door. Some of them do not touch in every game, so a route
// uses only the exits that the current area really has.
constexpr Link LINKS[] = {
	// Act 1
	{ 1, 2 }, { 2, 3 }, { 2, 8 }, { 3, 4 }, { 3, 9 }, { 3, 17 }, { 4, 10 }, { 5, 6 }, { 5, 10 }, { 6, 7 }, { 6, 11 }, { 6, 20 },
	{ 7, 12 }, { 7, 26 }, { 9, 13 }, { 10, 14 }, { 11, 15 }, { 12, 16 }, { 17, 18 }, { 17, 19 }, { 20, 21 }, { 21, 22 },
	{ 22, 23 }, { 23, 24 }, { 24, 25 }, { 26, 27 }, { 27, 28 }, { 28, 29 }, { 29, 30 }, { 30, 31 }, { 31, 32 }, { 32, 33 },
	{ 33, 34 }, { 34, 35 }, { 35, 36 }, { 36, 37 },
	// Act 2
	{ 40, 41 }, { 40, 47 }, { 40, 50 }, { 41, 42 }, { 41, 55 }, { 42, 43 }, { 42, 56 }, { 43, 44 }, { 43, 62 }, { 44, 45 },
	{ 44, 65 }, { 45, 58 }, { 46, 66 }, { 46, 67 }, { 46, 68 }, { 46, 69 }, { 46, 70 }, { 46, 71 }, { 46, 72 }, { 47, 48 },
	{ 48, 49 }, { 50, 51 }, { 51, 52 }, { 52, 53 }, { 53, 54 }, { 54, 74 }, { 55, 59 }, { 56, 57 }, { 57, 60 }, { 58, 61 },
	{ 62, 63 }, { 63, 64 },
	// Act 3
	{ 75, 76 }, { 76, 77 }, { 76, 78 }, { 76, 84 }, { 76, 85 }, { 77, 78 }, { 78, 79 }, { 78, 86 }, { 78, 88 }, { 79, 80 },
	{ 80, 81 }, { 80, 92 }, { 80, 94 }, { 80, 95 }, { 81, 82 }, { 81, 92 }, { 81, 96 }, { 81, 97 }, { 82, 83 }, { 82, 98 },
	{ 82, 99 }, { 83, 100 }, { 86, 87 }, { 87, 90 }, { 88, 89 }, { 89, 91 }, { 92, 93 }, { 100, 101 }, { 101, 102 },
	// Act 4
	{ 103, 104 }, { 104, 105 }, { 105, 106 }, { 106, 107 }, { 107, 108 },
	// Act 5
	{ 109, 110 }, { 110, 111 }, { 111, 112 }, { 112, 113 }, { 113, 114 }, { 113, 115 }, { 115, 116 }, { 115, 117 },
	{ 117, 118 }, { 118, 119 }, { 118, 120 }, { 120, 128 }, { 121, 122 }, { 122, 123 }, { 123, 124 }, { 128, 129 },
	{ 129, 130 }, { 130, 131 }, { 131, 132 },
};

// The areas that the key goes through, in the order of the story.
constexpr uint32_t DESTINATIONS[] = {
	8, 17, 5, 4, 25, 28, 37,       // Den of Evil, Blood Raven, Inifuss, Cairn Stones, Countess, Malus, Andariel
	49, 60, 64, 61, 74,            // Radament, cube, staff, amulet, Summoner
	85, 78, 91, 93, 94, 83, 102,   // eye, Gidbinn, brain, heart, Lam Esen's Tome, Compelling Orb, Mephisto
	105, 107, 108,                 // Izual, Hellforge, Diablo
	110, 111, 114, 124, 120, 131,  // Shenk, barbarians, Anya, Nihlathak, Ancients, Baal
};

constexpr int UNREACHABLE = 1000;

// The number of exits between each area and the destination.
inline auto DistancesTo(uint32_t destination) -> std::array<int, LEVEL_COUNT> {
	std::array<int, LEVEL_COUNT> distances;
	distances.fill(UNREACHABLE);
	if (destination >= LEVEL_COUNT) return distances;
	distances[destination] = 0;
	for (bool changed = true; changed;) {
		changed = false;
		for (const auto& link : LINKS) {
			const auto improve = [&](uint8_t from, uint8_t to) {
				if (distances[from] + 1 >= distances[to]) return;
				distances[to] = distances[from] + 1;
				changed       = true;
			};
			improve(link.from, link.to);
			improve(link.to, link.from);
		}
	}
	return distances;
}

// The next destination that can be reached from this area, or 0. The first call passes 0 as the current one.
inline auto NextDestination(uint32_t level, uint32_t current) -> uint32_t {
	const auto distances = DistancesTo(level);
	const auto count     = std::size(DESTINATIONS);
	const auto start     = std::find(std::begin(DESTINATIONS), std::end(DESTINATIONS), current) - std::begin(DESTINATIONS);
	for (size_t i = 1; i <= count; ++i) {
		const auto next = DESTINATIONS[current == 0 ? i - 1 : (start + i) % count];
		if (next != level && distances[next] < UNREACHABLE) return next;
	}
	return 0;
}

// The exit of this area that is closest to the destination, or null. The targets are sorted by distance to the player.
inline auto FindExitTowards(const std::vector<Target>& targets, uint32_t destination) -> const Target* {
	const auto    distances = DistancesTo(destination);
	const Target* best      = nullptr;
	int           shortest  = UNREACHABLE;
	for (const auto& target : targets) {
		if (target.kind != Target::Exit || target.level >= LEVEL_COUNT || distances[target.level] >= shortest) continue;
		shortest = distances[target.level];
		best     = &target;
	}
	return best;
}

// What the player came for: the first quest object or boss of the area.
inline auto FindGoal(const std::vector<Target>& targets) -> const Target* {
	for (const auto kind : { Target::Quest, Target::Boss })
		for (const auto& target : targets)
			if (target.kind == kind) return &target;
	return nullptr;
}

}
