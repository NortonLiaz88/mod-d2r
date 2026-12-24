#pragma once
// Counts the potions, moves them from the backpack to the belt, and says when one is not needed.
// Also picks up potions and gold from the ground, and drops a weak potion to make room for a stronger one.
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
	bool gold                 = true;           // picks up gold
	bool replace              = true;           // drops a weaker potion for a stronger one when it has the wanted number
	int  fullPercent          = 95;             // from here on, a potion is not needed; 0 never stops one
	// The type for each column of the belt. A column without one takes any type.
	std::optional<PotionType> columns[d2::BELT_COLUMNS] = { Life, Life, Mana, Mana };
};

struct PotionAction {
	enum Kind { None, MoveToBelt, PickUp, Hold, Place, Drop, GaveUp } kind = None;
	uint32_t id                                         = 0;
	uint32_t code                                       = 0;
};

inline auto IsTown(uint32_t level) -> bool { return level == 1 || level == 40 || level == 75 || level == 103 || level == 109; }

class PotionOrganizer {
public:
	PotionSettings settings;

	// True while the potion of the organizer is on the cursor, or on its way.
	auto IsHolding(uint32_t now) const -> bool {
		return m_heldId != 0 && (now - m_pendingStart < MAX_WAIT || (m_placeTries > 0 && now - m_placeStart < MAX_WAIT));
	}

	auto Count(PotionType type) const -> int { return m_counts[type]; }

	// The row in monstats.txt of the monster that delays a replacement, or -1.
	auto MonsterNearby() const -> int { return m_monster; }

	void Forget() {  // the game ended
		*this = PotionOrganizer { settings };
	}

	PotionOrganizer() = default;
	explicit PotionOrganizer(const PotionSettings& initial) : settings(initial) {}

	// Counts the potions and does one thing at most. Call it in each turn of the main loop.
	// To choose a column, a potion passes through the cursor. That does not start while the player holds a mouse button.
	auto Update(const d2::ItemApi& game, d2::Unit* player, d2::Room1* room, uint32_t level, bool mousePressed, uint32_t now) -> PotionAction {
		if (!player || !player->inventory) return {};
		auto* inventory = player->inventory;
		Read(game, inventory);
		if (auto* held = game.getCursorItem(inventory); held && held->id == m_heldId) {
			if (held->id == m_dropId && room && m_placeTries < DROP_TRIES && CanReplace(game, player, room)) return DropHeld(game, held, now);
			return PlaceHeld(game, inventory, held, now);
		}
		if (m_placeTries > 0) m_heldId = m_placeTries = 0;  // it arrived
		if (!settings.enabled || !CanAct(game, player)) return {};

		const auto ground = room ? FindOnGround(game, room) : GroundItems {};
		if (m_pending.kind != PotionAction::None) {
			const auto isPending = [&](const Potion& potion) { return potion.unit->id == m_pending.id; };
			const auto contains  = [&](const std::vector<Potion>& potions) { return std::any_of(potions.begin(), potions.end(), isPending); };
			const bool waiting   = m_pending.kind == PotionAction::Hold ? contains(m_belt) || contains(m_backpack)
				  : m_pending.kind == PotionAction::MoveToBelt          ? contains(m_backpack)
																		: contains(ground.potions) || std::any_of(ground.gold.begin(), ground.gold.end(), [&](const d2::Unit* gold) { return gold->id == m_pending.id; });
			const auto elapsed   = now - m_pendingStart;
			if (elapsed < MIN_INTERVAL || (waiting && elapsed < MAX_WAIT)) return {};
			auto done = std::exchange(m_pending, {});
			m_heldId  = 0;
			if (waiting) {
				m_ignoredUntil[done.id] = now + IGNORE_TIME;
				done.kind               = PotionAction::GaveUp;
				return done;
			}
		}
		if (m_replacement != 0 && now - m_replaceStart > REPLACE_WAIT) m_replacement = 0;
		m_dropId  = 0;
		m_monster = -1;
		PotionAction action;
		if (m_replacement != 0 && !IsTown(level)) action = PickUp(game, player, ground.potions, now);
		if (action.kind == PotionAction::None && !mousePressed) action = TakeFromWrongColumn(game, inventory, now);
		if (action.kind == PotionAction::None) action = MoveToBelt(game, inventory, mousePressed, now);
		if (action.kind == PotionAction::None && !IsTown(level)) action = PickUp(game, player, ground.potions, now);
		if (action.kind == PotionAction::None && !IsTown(level) && settings.gold) action = PickUpGold(game, player, ground.gold, now);
		if (action.kind == PotionAction::None && !IsTown(level) && settings.replace && !mousePressed) action = Replace(game, player, room, ground.potions, now);
		if (action.kind != PotionAction::None) {
			m_pending      = action;
			m_pendingStart = now;
			m_heldId       = action.kind == PotionAction::Hold ? action.id : 0;
			m_placeTries   = 0;
		}
		return action;
	}

	// True for a potion that would heal almost nothing.
	auto IsWasted(const d2::ItemApi& game, d2::Unit* player, d2::Unit* item) const -> bool {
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
	static constexpr uint32_t PLACE_WAIT   = 400;    // before it tries again to place the potion of the cursor
	static constexpr int      PLACE_TRIES  = 5;
	static constexpr uint32_t IGNORE_TIME  = 60000;  // for a potion that the game did not move

	static constexpr int      DROP_TRIES   = 2;
	static constexpr uint32_t REPLACE_WAIT = 5000;   // from the choice of a weak potion until the strong one is picked up
	static constexpr int      SAFE_DISTANCE = 20;    // to a monster, in subtiles

	struct Potion {
		d2::Unit*  unit;
		PotionKind kind;
		int        slot = -1;  // in the belt
	};

	struct GroundItems {
		std::vector<Potion>    potions;
		std::vector<d2::Unit*> gold;
	};

	std::vector<Potion>          m_belt, m_backpack;
	int                          m_counts[POTION_TYPES] {};
	std::optional<PotionType>    m_columns[d2::BELT_COLUMNS];  // the last type in each column of the belt
	std::set<uint32_t>           m_owned;                      // potions that were carried; on the ground, the player dropped them
	std::map<uint32_t, uint32_t> m_ignoredUntil;
	PotionAction                 m_pending;
	uint32_t                     m_pendingStart = 0;
	uint32_t                     m_heldId       = 0;  // the potion that the organizer takes to the cursor
	int                          m_placeTries   = 0;
	uint32_t                     m_placeStart   = 0;
	uint32_t                     m_dropId       = 0;  // the weak potion that goes from the cursor to the ground
	uint32_t                     m_replacement  = 0;  // the strong one on the ground
	uint32_t                     m_replaceStart = 0;
	int                          m_monster      = -1;

	// Finds and counts the potions.
	void Read(const d2::ItemApi& game, d2::Inventory* inventory) {
		std::fill(std::begin(m_counts), std::end(m_counts), 0);
		m_belt.clear();
		m_backpack.clear();
		const auto add = [&](std::vector<Potion>* list, d2::Unit* unit, int slot) {
			const auto kind = KindOf(game.getCode(unit));
			if (!kind) return;
			++m_counts[kind->type];
			m_owned.insert(unit->id);
			if (list) list->push_back({ unit, *kind, slot });
			if (slot >= 0 && slot < d2::BELT_COLUMNS) m_columns[slot] = kind->type;
		};
		for (int slot = 0; slot < d2::BELT_SLOTS; ++slot)
			if (auto* unit = game.getBeltItem(inventory, slot)) add(&m_belt, unit, slot);
		for (auto* unit = game.getFirstItem(inventory); unit; unit = game.getNextItem(unit))
			if (unit->type == d2::UNIT_ITEM && unit->mode == d2::ITEM_STORED && game.getPage(unit) == d2::PAGE_BACKPACK) add(&m_backpack, unit, -1);
		if (auto* held = game.getCursorItem(inventory)) add(nullptr, held, -1);
	}

	static auto CanAct(const d2::ItemApi& game, d2::Unit* player) -> bool {
		if (game.getCursorItem(player->inventory) || game.getStat(player, d2::STAT_LIFE, 0) <= 0) return false;
		return std::none_of(std::begin(d2::PANELS), std::end(d2::PANELS), [&](int panel) { return game.panels[panel] != 0; });
	}

	auto IsIgnored(uint32_t id, uint32_t now) const -> bool {
		const auto found = m_ignoredUntil.find(id);
		return found != m_ignoredUntil.end() && static_cast<int32_t>(now - found->second) < 0;
	}

	// A column without a type in the settings stays, when it is empty, for the type that was there.
	auto IsRightColumn(int slot, PotionType type) const -> bool {
		const int column = slot % d2::BELT_COLUMNS;
		return settings.columns[column].value_or(m_columns[column].value_or(type)) == type;
	}

	// The lowest free slot in a column for this type, or -1. A column with something else in it has no place.
	auto FindBeltPlace(const d2::ItemApi& game, d2::Inventory* inventory, PotionType type) const -> int {
		auto*       belt = game.getWornItem(inventory, d2::BODY_BELT);
		d2::BeltRow row {};
		game.getBeltRow(belt ? game.getBeltType(belt) : d2::NO_BELT, 0, &row);
		const int count = std::min<int>(row.slotCount, d2::BELT_SLOTS);
		for (int column = 0; column < d2::BELT_COLUMNS; ++column) {
			if (!IsRightColumn(column, type)) continue;
			int  place = -1;
			bool mixed = false;
			for (int slot = column; slot < count; slot += d2::BELT_COLUMNS) {
				auto*      unit = game.getBeltItem(inventory, slot);
				const auto kind = unit ? KindOf(game.getCode(unit)) : std::nullopt;
				if (!unit && place < 0) place = slot;
				mixed = mixed || (unit && (!kind || kind->type != type));
			}
			if (place >= 0 && !mixed) return place;
		}
		return -1;
	}

	// The number of a free square of the backpack, or -1.
	static auto FindBackpackPlace(const d2::Inventory* inventory) -> int {
		if (!inventory->grids || inventory->gridCount <= d2::BACKPACK_GRID) return -1;
		const auto& grid = inventory->grids[d2::BACKPACK_GRID];
		const int   size = grid.items ? grid.width * grid.height : 0;
		for (int i = 0; i < size; ++i)
			if (!grid.items[i]) return i;
		return -1;
	}

	auto PlaceHeld(const d2::ItemApi& game, d2::Inventory* inventory, d2::Unit* held, uint32_t now) -> PotionAction {
		if (m_placeTries > 0 && now - m_placeStart < PLACE_WAIT) return {};
		const auto code = game.getCode(held);
		const auto kind = KindOf(code);
		m_pending       = {};
		if (!kind || m_placeTries >= PLACE_TRIES) {  // the player can place it
			m_heldId = m_placeTries = 0;
			m_ignoredUntil[held->id] = now + IGNORE_TIME;
			return { PotionAction::GaveUp, held->id, code };
		}
		// After two tries in the belt, the backpack gets a chance.
		const int slot   = m_placeTries < 2 ? FindBeltPlace(game, inventory, kind->type) : -1;
		const int square = FindBackpackPlace(inventory);
		++m_placeTries;
		m_placeStart = now;
		if (slot >= 0) {
			game.sendIdAndSlot(d2::COMMAND_PLACE_IN_BELT, held->id, slot);
		} else if (square >= 0) {
			const int width = inventory->grids[d2::BACKPACK_GRID].width;
			game.sendIdAndPlace(d2::COMMAND_PLACE_IN_BACKPACK, held->id, square % width, square / width, d2::PAGE_BACKPACK);
		} else {
			return {};
		}
		return { PotionAction::Place, held->id, code };
	}

	// Takes a potion out of a column of another type, if it has a better place. The highest one goes first.
	auto TakeFromWrongColumn(const d2::ItemApi& game, d2::Inventory* inventory, uint32_t now) const -> PotionAction {
		for (auto potion = m_belt.rbegin(); potion != m_belt.rend(); ++potion) {
			const auto type = settings.columns[potion->slot % d2::BELT_COLUMNS];
			if (!type || *type == potion->kind.type || IsIgnored(potion->unit->id, now) || game.isBusy(potion->unit)) continue;
			if (FindBeltPlace(game, inventory, potion->kind.type) < 0 && FindBackpackPlace(inventory) < 0) continue;
			game.sendId(d2::COMMAND_HOLD_FROM_BELT, potion->unit->id);
			return { PotionAction::Hold, potion->unit->id, game.getCode(potion->unit) };
		}
		return {};
	}

	// The game has a command for this, but it picks the column. When it would pick a wrong one, the potion goes through the cursor.
	auto MoveToBelt(const d2::ItemApi& game, d2::Inventory* inventory, bool mousePressed, uint32_t now) -> PotionAction {
		std::stable_sort(m_backpack.begin(), m_backpack.end(), [](const Potion& a, const Potion& b) { return a.kind.tier < b.kind.tier; });
		for (const auto& potion : m_backpack) {
			const auto id = potion.unit->id;
			if (IsIgnored(id, now) || game.isBusy(potion.unit) || FindBeltPlace(game, inventory, potion.kind.type) < 0) continue;
			int slot = -1;
			if (game.findBeltSlot(inventory, potion.unit, &slot) && slot >= 0 && slot < d2::BELT_SLOTS && IsRightColumn(slot, potion.kind.type)) {
				game.sendId(d2::COMMAND_MOVE_TO_BELT, id);
				return { PotionAction::MoveToBelt, id, game.getCode(potion.unit) };
			}
			if (mousePressed) continue;
			game.sendId(d2::COMMAND_HOLD_FROM_BACKPACK, id);
			return { PotionAction::Hold, id, game.getCode(potion.unit) };
		}
		return {};
	}

	static auto FindOnGround(const d2::ItemApi& game, d2::Room1* room) -> GroundItems {
		GroundItems items;
		for (uint32_t i = 0; i < room->neighborCount; ++i) {
			auto* nearby = room->neighbors[i];
			for (auto* unit = nearby ? nearby->firstUnit : nullptr; unit; unit = unit->nextInRoom) {
				if (unit->type != d2::UNIT_ITEM || unit->mode != d2::ITEM_ON_GROUND) continue;
				const auto code = game.getCode(unit);
				if (code == ItemCode("gld ")) items.gold.push_back(unit);
				else if (const auto kind = KindOf(code)) items.potions.push_back({ unit, *kind });
			}
		}
		return items;
	}

	static auto IsInReach(const d2::ItemApi& game, d2::Unit* player, d2::Unit* item) -> bool {
		return game.getDistance(player, item) <= d2::PICK_UP_DISTANCE && !game.isBlocked(player, item, d2::BLOCKS_PICKING_UP);
	}

	auto PickUpGold(const d2::ItemApi& game, d2::Unit* player, const std::vector<d2::Unit*>& ground, uint32_t now) const -> PotionAction {
		if (ground.empty() || game.getStat(player, d2::STAT_GOLD, 0) >= game.getGoldLimit(player)) return {};
		for (auto* gold : ground) {
			if (IsIgnored(gold->id, now) || !IsInReach(game, player, gold)) continue;
			game.sendUnit(d2::COMMAND_PICK_UP, d2::UNIT_ITEM, gold->id, 0);
			return { PotionAction::PickUp, gold->id, ItemCode("gld ") };
		}
		return {};
	}

	auto FindMonster(const d2::ItemApi& game, d2::Unit* player, d2::Room1* room) const -> int {
		for (uint32_t i = 0; i < room->neighborCount; ++i) {
			auto* nearby = room->neighbors[i];
			for (auto* unit = nearby ? nearby->firstUnit : nullptr; unit; unit = unit->nextInRoom) {
				if (unit->type != d2::UNIT_MONSTER || unit->mode == d2::MONSTER_DYING || unit->mode == d2::MONSTER_DEAD) continue;
				if (game.getDistance(player, unit) <= SAFE_DISTANCE && game.getAlignment(unit) != d2::ALIGNMENT_GOOD) return static_cast<int>(unit->row);
			}
		}
		return -1;
	}

	// True while the strong potion is still there.
	auto CanReplace(const d2::ItemApi& game, d2::Unit* player, d2::Room1* room) const -> bool {
		const auto potions = FindOnGround(game, room).potions;
		return std::any_of(potions.begin(), potions.end(), [&](const Potion& potion) { return potion.unit->id == m_replacement && IsInReach(game, player, potion.unit); });
	}

	auto DropHeld(const d2::ItemApi& game, d2::Unit* held, uint32_t now) -> PotionAction {
		if (m_placeTries > 0 && now - m_placeStart < PLACE_WAIT) return {};
		m_pending = {};
		++m_placeTries;
		m_placeStart = now;
		if (m_placeTries == DROP_TRIES) m_ignoredUntil[m_replacement] = now + IGNORE_TIME;  // does not start again if this fails too
		game.sendId(d2::COMMAND_DROP, held->id);
		return { PotionAction::Drop, held->id, game.getCode(held) };
	}

	// With the wanted number of potions, takes the weakest one to the cursor when a stronger one is in reach.
	// The weak one goes first, because the belt and the backpack can be full.
	auto Replace(const d2::ItemApi& game, d2::Unit* player, d2::Room1* room, std::vector<Potion> ground, uint32_t now) -> PotionAction {
		std::stable_sort(ground.begin(), ground.end(), [](const Potion& a, const Potion& b) { return a.kind.tier > b.kind.tier; });
		for (const auto& strong : ground) {
			const auto type = strong.kind.type;
			if (settings.wanted[type] <= 0 || m_counts[type] < settings.wanted[type]) continue;
			if (m_owned.contains(strong.unit->id) || IsIgnored(strong.unit->id, now) || !IsInReach(game, player, strong.unit)) continue;
			const Potion* weak = nullptr;
			for (const auto* list : { &m_backpack, &m_belt })
				for (const auto& potion : *list) {
					if (potion.kind.type != type || potion.kind.tier >= strong.kind.tier || IsIgnored(potion.unit->id, now) || game.isBusy(potion.unit)) continue;
					if (!weak || potion.kind.tier < weak->kind.tier) weak = &potion;
				}
			if (!weak) continue;
			m_monster = FindMonster(game, player, room);
			if (m_monster >= 0) return {};
			m_dropId       = weak->unit->id;
			m_replacement  = strong.unit->id;
			m_replaceStart = now;
			game.sendId(weak->slot >= 0 ? d2::COMMAND_HOLD_FROM_BELT : d2::COMMAND_HOLD_FROM_BACKPACK, m_dropId);
			return { PotionAction::Hold, m_dropId, game.getCode(weak->unit) };
		}
		return {};
	}

	// Takes the best potion that the character can reach without walking.
	auto PickUp(const d2::ItemApi& game, d2::Unit* player, const std::vector<Potion>& ground, uint32_t now) -> PotionAction {
		const Potion* best = nullptr;
		for (const auto& potion : ground) {
			if (potion.unit->id != m_replacement && m_counts[potion.kind.type] >= settings.wanted[potion.kind.type]) continue;
			if (best && best->kind.tier >= potion.kind.tier) continue;
			if (m_owned.contains(potion.unit->id) || IsIgnored(potion.unit->id, now)) continue;
			if (!IsInReach(game, player, potion.unit)) continue;
			if (FindBeltPlace(game, player->inventory, potion.kind.type) < 0 && FindBackpackPlace(player->inventory) < 0) continue;
			best = &potion;
		}
		if (!best) return {};
		game.sendUnit(d2::COMMAND_PICK_UP, d2::UNIT_ITEM, best->unit->id, 0);
		if (best->unit->id == m_replacement) m_replacement = 0;
		return { PotionAction::PickUp, best->unit->id, game.getCode(best->unit) };
	}
};

}
