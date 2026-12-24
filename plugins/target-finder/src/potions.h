#pragma once
// Counts the potions, moves them from the backpack to the belt, picks them up from the ground, and says when one is not needed.
#include "game.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace target_finder {

enum PotionType { Life, Mana, Rejuvenation, POTION_TYPES };

struct PotionKind {
	PotionType type;
	int        tier;  // a higher one heals more
};

constexpr auto ItemCode(const char (&text)[5]) -> uint32_t {
	uint32_t code = 0;
	for (int i = 3; i >= 0; --i) code = code << 8 | static_cast<uint8_t>(text[i]);
	return code;
}

inline auto KindOf(uint32_t code) -> std::optional<PotionKind> {
	const int last = static_cast<int>(code >> 16 & 0xFF) - '0';
	const uint32_t family = code & 0xFF00FFFF;
	if (last >= 1 && last <= 5 && family == (ItemCode("hp1 ") & 0xFF00FFFF)) return PotionKind { Life, last };
	if (last >= 1 && last <= 5 && family == (ItemCode("mp1 ") & 0xFF00FFFF)) return PotionKind { Mana, last };
	if (code == ItemCode("rvs ")) return PotionKind { Rejuvenation, 1 };
	if (code == ItemCode("rvl ")) return PotionKind { Rejuvenation, 2 };
	return std::nullopt;
}

struct PotionSettings {
	bool enabled              = true;
	int  wanted[POTION_TYPES] = { 10, 10, 4 };  // in the belt and the backpack together; 0 picks up none
	int  fullPercent          = 95;             // from here on, a potion is not needed; 0 never stops one
};

struct PotionAction {
	enum Kind { None, MoveToBelt, PickUp, GaveUp } kind = None;
	uint32_t id                                         = 0;
	uint32_t code                                       = 0;
};

inline auto IsTown(uint32_t level) -> bool { return level == 1 || level == 40 || level == 75 || level == 103 || level == 109; }

class PotionOrganizer {
public:
	PotionSettings settings;

	auto Count(PotionType type) const -> int { return m_counts[type]; }

	void Forget() {  // the game ended
		*this = PotionOrganizer { settings };
	}

	PotionOrganizer() = default;
	explicit PotionOrganizer(const PotionSettings& initial) : settings(initial) {}

	// Counts the potions and does one thing at most. Call it in each turn of the main loop.
	auto Update(const d2::PotionApi& game, d2::Unit* player, d2::Room1* room, uint32_t level, uint32_t now) -> PotionAction {
		if (!player || !player->inventory) return {};
		auto* inventory = player->inventory;
		auto  backpack  = Read(game, inventory);
		if (!settings.enabled || !CanAct(game, player)) return {};

		const auto ground = room ? FindOnGround(game, room) : std::vector<Potion> {};
		if (m_pending.kind != PotionAction::None) {
			const auto& places   = m_pending.kind == PotionAction::MoveToBelt ? backpack : ground;
			const bool  waiting  = std::any_of(places.begin(), places.end(), [&](const Potion& potion) { return potion.unit->id == m_pending.id; });
			const auto  elapsed  = now - m_pendingStart;
			if (elapsed < MIN_INTERVAL || (waiting && elapsed < MAX_WAIT)) return {};
			auto done      = std::exchange(m_pending, {});
			if (waiting) {
				m_ignoredUntil[done.id] = now + IGNORE_TIME;
				done.kind               = PotionAction::GaveUp;
				return done;
			}
		}
		auto action = MoveToBelt(game, inventory, backpack, now);
		if (action.kind == PotionAction::None && !IsTown(level)) action = PickUp(game, player, ground, now);
		if (action.kind != PotionAction::None) {
			m_pending      = action;
			m_pendingStart = now;
		}
		return action;
	}

	// True for a potion that would heal almost nothing.
	auto IsWasted(const d2::PotionApi& game, d2::Unit* player, d2::Unit* item) const -> bool {
		if (!settings.enabled || settings.fullPercent <= 0 || !player || !item || item->type != d2::UNIT_ITEM) return false;
		const auto kind = KindOf(game.getCode(item));
		if (!kind) return false;
		const auto isFull = [&](int stat, int most) {
			return most > 0 && static_cast<int64_t>(game.getStat(player, stat, 0)) * 100 >= static_cast<int64_t>(most) * settings.fullPercent;
		};
		const bool life = isFull(d2::STAT_LIFE, game.getMaxLife(player));
		const bool mana = isFull(d2::STAT_MANA, game.getMaxMana(player));
		return kind->type == Life ? life : kind->type == Mana ? mana : life && mana;
	}

private:
	static constexpr uint32_t MIN_INTERVAL = 300;    // milliseconds between two actions
	static constexpr uint32_t MAX_WAIT     = 1500;   // for the game to do one
	static constexpr uint32_t IGNORE_TIME  = 60000;  // for a potion that the game did not move

	struct Potion {
		d2::Unit*  unit;
		PotionKind kind;
	};

	int                          m_counts[POTION_TYPES] {};
	std::optional<PotionType>    m_columns[d2::BELT_COLUMNS];  // the last type in each column of the belt
	std::set<uint32_t>           m_owned;                      // potions that were carried; on the ground, the player dropped them
	std::map<uint32_t, uint32_t> m_ignoredUntil;
	PotionAction                 m_pending;
	uint32_t                     m_pendingStart = 0;

	// Counts the potions and returns the ones in the backpack.
	auto Read(const d2::PotionApi& game, d2::Inventory* inventory) -> std::vector<Potion> {
		std::fill(std::begin(m_counts), std::end(m_counts), 0);
		std::vector<Potion> backpack;
		for (int slot = 0; slot < d2::BELT_SLOTS; ++slot) {
			auto*      unit = game.getBeltItem(inventory, slot);
			const auto kind = unit ? KindOf(game.getCode(unit)) : std::nullopt;
			if (!kind) continue;
			++m_counts[kind->type];
			m_owned.insert(unit->id);
			if (slot < d2::BELT_COLUMNS) m_columns[slot] = kind->type;
		}
		for (auto* unit = game.getFirstItem(inventory); unit; unit = game.getNextItem(unit)) {
			if (unit->type != d2::UNIT_ITEM || unit->mode != d2::ITEM_STORED || game.getPage(unit) != d2::PAGE_BACKPACK) continue;
			if (const auto kind = KindOf(game.getCode(unit))) {
				++m_counts[kind->type];
				m_owned.insert(unit->id);
				backpack.push_back({ unit, *kind });
			}
		}
		return backpack;
	}

	static auto CanAct(const d2::PotionApi& game, d2::Unit* player) -> bool {
		if (game.getCursorItem(player->inventory) || game.getStat(player, d2::STAT_LIFE, 0) <= 0) return false;
		return std::none_of(std::begin(d2::PANELS), std::end(d2::PANELS), [&](int panel) { return game.panels[panel] != 0; });
	}

	auto IsIgnored(uint32_t id, uint32_t now) const -> bool {
		const auto found = m_ignoredUntil.find(id);
		return found != m_ignoredUntil.end() && static_cast<int32_t>(now - found->second) < 0;
	}

	// The game picks the column. An empty column stays free for the type that was there.
	auto MoveToBelt(const d2::PotionApi& game, d2::Inventory* inventory, std::vector<Potion>& backpack, uint32_t now) const -> PotionAction {
		std::stable_sort(backpack.begin(), backpack.end(), [](const Potion& a, const Potion& b) { return a.kind.tier < b.kind.tier; });
		for (const auto& potion : backpack) {
			int slot = -1;
			if (IsIgnored(potion.unit->id, now) || game.isBusy(potion.unit)) continue;
			if (!game.findBeltSlot(inventory, potion.unit, &slot) || slot < 0 || slot >= d2::BELT_SLOTS) continue;
			if (m_columns[slot % d2::BELT_COLUMNS].value_or(potion.kind.type) != potion.kind.type) continue;
			game.sendId(d2::COMMAND_MOVE_TO_BELT, potion.unit->id);
			return { PotionAction::MoveToBelt, potion.unit->id, game.getCode(potion.unit) };
		}
		return {};
	}

	static auto FindOnGround(const d2::PotionApi& game, d2::Room1* room) -> std::vector<Potion> {
		std::vector<Potion> potions;
		for (uint32_t i = 0; i < room->neighborCount; ++i) {
			auto* nearby = room->neighbors[i];
			for (auto* unit = nearby ? nearby->firstUnit : nullptr; unit; unit = unit->nextInRoom) {
				if (unit->type != d2::UNIT_ITEM || unit->mode != d2::ITEM_ON_GROUND) continue;
				if (const auto kind = KindOf(game.getCode(unit))) potions.push_back({ unit, *kind });
			}
		}
		return potions;
	}

	static auto HasPlace(const d2::PotionApi& game, d2::Inventory* inventory, d2::Unit* item) -> bool {
		int slot = -1;
		if (game.findBeltSlot(inventory, item, &slot)) return true;
		if (!inventory->grids || inventory->gridCount <= d2::BACKPACK_GRID) return false;
		const auto& grid = inventory->grids[d2::BACKPACK_GRID];
		return grid.items && std::find(grid.items, grid.items + grid.width * grid.height, nullptr) != grid.items + grid.width * grid.height;
	}

	// Takes the best potion that the character can reach without walking.
	auto PickUp(const d2::PotionApi& game, d2::Unit* player, const std::vector<Potion>& ground, uint32_t now) const -> PotionAction {
		const Potion* best = nullptr;
		for (const auto& potion : ground) {
			if (m_counts[potion.kind.type] >= settings.wanted[potion.kind.type]) continue;
			if (best && best->kind.tier >= potion.kind.tier) continue;
			if (m_owned.contains(potion.unit->id) || IsIgnored(potion.unit->id, now)) continue;
			if (game.getDistance(player, potion.unit) > d2::PICK_UP_DISTANCE) continue;
			if (game.isBlocked(player, potion.unit, d2::BLOCKS_PICKING_UP) || !HasPlace(game, player->inventory, potion.unit)) continue;
			best = &potion;
		}
		if (!best) return {};
		game.sendUnit(d2::COMMAND_PICK_UP, d2::UNIT_ITEM, best->unit->id, 0);
		return { PotionAction::PickUp, best->unit->id, game.getCode(best->unit) };
	}
};

}
