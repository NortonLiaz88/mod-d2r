#pragma once
// Uses the skill of a key at once, and opens a portal or drinks a potion of the backpack with one key.
#include "arrow.h"
#include "potions.h"

#include <string>

namespace target_finder {

// The keys that select a skill also use it, as if the player held the right mouse button until the key goes up.
class QuickCast {
public:
	bool enabled = true;

	// Selects the skill of a key, like the game does. The code is the one of the key or mouse button, or 0.
	void OnSkillKey(const d2::SkillApi& game, const d2::DrawApi& draw, int slot, int code, bool canCast) {
		constexpr int NONE = -1;
		const int     last = std::exchange(*game.lastSlot, NONE);
		game.selectSkill(slot);
		const bool selected = *game.lastSlot == slot;  // the character may not have the skill now
		if (!selected) *game.lastSlot = last;
		if (!enabled || !selected || !canCast || code == 0 || code == m_code) return;  // a held key repeats
		if (game.isLeftSkill[slot] != 0 || !IsOverWorld(game, draw)) return;
		Release(game, draw);
		Click(game, draw, RIGHT_DOWN, 4, 1);
		m_code = code;
	}

	template <typename IsHeld>
	void Update(const d2::SkillApi& game, const d2::DrawApi& draw, IsHeld isHeld) {
		if (m_code != 0 && !isHeld(m_code)) Release(game, draw);
	}

	void Release(const d2::SkillApi& game, const d2::DrawApi& draw) {
		if (m_code == 0) return;
		m_code         = 0;
		*game.released = 1;
		Click(game, draw, RIGHT_UP, 16, 0);
	}

	void Forget(const d2::SkillApi& game) {  // the character left the game
		if (m_code != 0) *game.rightHeld = 0;
		m_code = 0;
	}

private:
	static constexpr int RIGHT_DOWN = 3, RIGHT_UP = 5;

	int m_code = 0;  // the key that holds the button

	// Does what the game does for a button of the mouse. While rightHeld is not 0, the game repeats the skill.
	static void Click(const d2::SkillApi& game, const d2::DrawApi& draw, int action, int button, int held) {
		*game.lastButton = button;
		*game.leftHeld   = 0;
		*game.waiting    = 0;
		*game.rightHeld  = held;
		*game.rightHeld  = game.clickWorld(action, *draw.mouseX, *draw.mouseY, held ? game.getClickKeys() : 0);
	}

	static auto IsOverWorld(const d2::SkillApi& game, const d2::DrawApi& draw) -> bool {
		constexpr int RIGHT_PANEL = 1, LEFT_PANEL = 2, BAR = 47;
		const int     side = *draw.mouseX < *draw.screenWidth / 2 ? LEFT_PANEL : RIGHT_PANEL;
		return (*game.openPanels & side) == 0 && *draw.mouseY < *draw.screenHeight - BAR;
	}
};

// Whether the player chose this key for something in the options of the game.
inline auto IsGameKey(const d2::SkillApi& game, int code) -> bool {
	return std::any_of(game.keys, game.keys + d2::KEY_COUNT, [&](const d2::GameKey& key) { return key.code == code; });
}

template <typename Accepts>
auto FindInBackpack(const d2::ItemApi& game, d2::Unit* player, Accepts accepts) -> d2::Unit* {
	for (auto* unit = game.getFirstItem(player->inventory); unit; unit = game.getNextItem(unit))
		if (unit->type == d2::UNIT_ITEM && unit->mode == d2::ITEM_STORED && game.getPage(unit) == d2::PAGE_BACKPACK && accepts(unit)) return unit;
	return nullptr;
}

// A tome that is not empty, or a scroll.
inline auto FindPortal(const d2::ItemApi& game, d2::Unit* player) -> d2::Unit* {
	auto* tome = FindInBackpack(game, player, [&](d2::Unit* unit) { return game.getCode(unit) == ItemCode("tbk ") && game.getStat(unit, d2::STAT_QUANTITY, 0) > 0; });
	return tome ? tome : FindInBackpack(game, player, [&](d2::Unit* unit) { return game.getCode(unit) == ItemCode("tsc "); });
}

// The small one heals 35%, so it is enough when more than 65% is left.
inline auto FindRejuvenation(const d2::ItemApi& game, d2::Unit* player) -> d2::Unit* {
	const bool small = static_cast<int64_t>(game.getStat(player, d2::STAT_LIFE, 0)) * 100 >= static_cast<int64_t>(game.getMaxLife(player)) * 65;
	for (const auto code : { small ? ItemCode("rvs ") : ItemCode("rvl "), small ? ItemCode("rvl ") : ItemCode("rvs ") })
		if (auto* unit = FindInBackpack(game, player, [&](d2::Unit* item) { return game.getCode(item) == code; })) return unit;
	return nullptr;
}

// The place is the one of the character, in subtiles.
inline void UseFromBackpack(const d2::ItemApi& game, d2::Unit* item, Point place) {
	if (!game.isBusy(item)) game.sendUnit(d2::COMMAND_USE_FROM_BACKPACK, item->id, place.x, place.y);
}

}
