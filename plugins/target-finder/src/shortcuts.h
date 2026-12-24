#pragma once
// Uses the skill of a key at once, and opens a portal or drinks a potion of the backpack with one key.
#include "arrow.h"
#include "potions.h"

#include <string>

namespace target_finder {

// Each key of a skill works like one more button of the mouse: it uses its skill while the player holds it, and then the
// right button gets its own skill back.
class QuickCast {
public:
	bool enabled = true;

	// The code is the one of the key or mouse button, or 0.
	void OnSkillKey(const d2::SkillApi& game, const d2::DrawApi& draw, d2::Unit* player, int slot, int code, bool inTown, bool canCast, uint32_t now) {
		if (!enabled || !player || !player->skills) return game.selectSkill(slot);
		if (code != 0 && code == m_code) return;  // a held key repeats
		Release(game, draw, now);
		if (!m_waits || RightSkill(player) != m_used) m_own = RightSkill(player);

		// The right button can use every skill, so the ones that the player chose for the left button go there too.
		constexpr int NONE = -1;
		const int     left = std::exchange(game.isLeftSkill[slot], 0), last = std::exchange(*game.lastSlot, NONE);
		game.selectSkill(slot);
		game.isLeftSkill[slot] = left;
		if (*game.lastSlot != slot) {  // the character does not have the skill now
			*game.lastSlot = last;
			return;
		}
		m_waits          = true;
		m_releaseTime    = now;
		m_used           = RightSkill(player);
		const auto flags = m_used.id >= 0 ? player->skills->right->row->flags : 0;
		if ((flags & d2::SKILL_AURA) != 0 && (flags & d2::SKILL_PASSIVE) == 0) {  // an aura works while it is on the button
			m_waits = false;
			return;
		}
		if (!canCast || code == 0 || (inTown && (flags & d2::SKILL_IN_TOWN) == 0) || !IsOverWorld(game, draw)) return GiveBack(game, player);
		Click(game, draw, RIGHT_DOWN, 4, 1);
		m_code = code;
	}

	template <typename IsHeld>
	void Update(const d2::SkillApi& game, const d2::DrawApi& draw, d2::Unit* player, IsHeld isHeld, uint32_t now) {
		if (m_code != 0 && !isHeld(m_code)) Release(game, draw, now);
		if (m_waits && m_code == 0 && (isHeld(VK_RBUTTON) || IsDone(player, isHeld(VK_LBUTTON), now - m_releaseTime))) GiveBack(game, player);
	}

	void Forget(const d2::SkillApi& game) {  // the character left the game
		if (m_code != 0) *game.rightHeld = 0;
		m_code  = 0;
		m_waits = false;
	}

private:
	static constexpr int RIGHT_DOWN = 3, RIGHT_UP = 5;

	struct Choice {
		int  id = -1, item = -1;
		auto operator==(const Choice&) const -> bool = default;
	};

	int      m_code = 0;       // the key that holds the button
	bool     m_waits = false;  // the right button has the skill of a key
	Choice   m_own, m_used;    // the skill of the right button, and the one of the key
	uint32_t m_releaseTime = 0;

	static auto RightSkill(const d2::Unit* player) -> Choice {
		const auto* skill = player->skills ? player->skills->right : nullptr;
		return skill && skill->row ? Choice { skill->row->id, skill->item } : Choice {};
	}

	void Release(const d2::SkillApi& game, const d2::DrawApi& draw, uint32_t now) {
		if (m_code == 0) return;
		m_code         = 0;
		m_releaseTime  = now;
		*game.released = 1;
		Click(game, draw, RIGHT_UP, 16, 0);
	}

	// The game may need the skill until the movement ends. A character that walks may be on the way to its target.
	static auto IsDone(const d2::Unit* player, bool playerWalks, uint32_t elapsed) -> bool {
		constexpr uint32_t START = 120, WALK = 1500, MOST = 4000;  // milliseconds
		if (elapsed < START) return false;
		if (elapsed >= MOST) return true;
		switch (player->mode) {
		case d2::PLAYER_NEUTRAL:
		case d2::PLAYER_NEUTRAL_IN_TOWN:
		case d2::PLAYER_IS_HIT: return true;
		case d2::PLAYER_WALKS:
		case d2::PLAYER_RUNS:
		case d2::PLAYER_WALKS_IN_TOWN: return playerWalks || elapsed >= WALK;
		default: return false;
		}
	}

	void GiveBack(const d2::SkillApi& game, d2::Unit* player) {
		m_waits = false;
		if (m_own.id < 0 || m_own == m_used || RightSkill(player) != m_used) return;  // the player chose another one
		game.sendIdAndSlot(d2::COMMAND_SELECT_SKILL, static_cast<uint32_t>(m_own.id), static_cast<uint32_t>(m_own.item));
		game.setRightSkill(player, m_own.id, m_own.item);
	}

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
