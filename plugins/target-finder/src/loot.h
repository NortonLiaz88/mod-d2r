#pragma once
// Changes how the names of the items on the ground look, hides the ones without value, and tells when a good one drops.
// It never moves an item. The idea of the filter comes from d2lootfilter (https://github.com/dschu012/d2lootfilter).
#include "hints.h"
#include "map_icons.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace target_finder {

enum HiddenLoot { HIDE_NOTHING, HIDE_JUNK, HIDE_PLAIN, HIDE_MAGIC, HIDDEN_LOOT };

struct LootSettings {
	bool colors  = true;       // runes, gems, potions and the best items
	bool details = true;       // sockets and ethereal
	bool levels  = false;      // the level of the item
	int  hidden  = HIDE_JUNK;  // each step also hides the ones of the steps before
	int  gold    = 0;          // hides the piles with less
	bool notify  = true;       // a message and a sound when a good item drops
	bool marks   = true;       // good items on the automap
	int  rune    = 8;          // from this number on, a rune is a good item
};

struct Loot {
	enum Good { No, Unique, Set, Rune };
	uint32_t code = 0, quality = NORMAL;
	int      type = 0;
	int      rune = 0;  // its number, from 1 to 33
	int      sockets = 0, level = 0, gold = 0;
	bool     gear = false, jewelry = false, ethereal = false, quest = false;
};

constexpr uint32_t QUALITY_INFERIOR = 1;
constexpr uint32_t FLAG_SOCKETED = 0x800, FLAG_ETHEREAL = 0x400000;
constexpr int TYPE_GOLD = 4, TYPE_BOLTS = 6, TYPE_ARROWS = 5, TYPE_BOOK = 18, TYPE_SCROLL = 22, TYPE_THROWN_POTION = 38, TYPE_KEY = 41, TYPE_LIFE_POTION = 76, TYPE_MANA_POTION = 77,
			  TYPE_REJUVENATION_POTION = 78, TYPE_STAMINA_POTION = 79, TYPE_ANTIDOTE = 80, TYPE_THAWING_POTION = 81;

// Colors of the text of the game.
constexpr int TEXT_RED = 1, TEXT_BLUE = 3, TEXT_ORANGE = 8, TEXT_DARK_GREEN = 10, TEXT_PURPLE = 11;

inline auto ReadLoot(const d2::ItemApi& items, const d2::HintApi& game, const d2::LootApi& loot, d2::Unit* unit) -> Loot {
	Loot       item;
	const auto flags = game.getFlags(unit, 0xFFFFFFFF, 0, "");
	const auto is    = [&](int type) { return game.isType(unit, type) != 0; };
	item.code        = items.getCode(unit);
	item.quality     = game.getQuality(unit);
	item.jewelry     = is(TYPE_RING) || is(TYPE_AMULET) || is(TYPE_CHARM) || is(TYPE_JEWEL);
	item.gear        = is(TYPE_WEAPON) || is(TYPE_ARMOR);
	item.ethereal    = (flags & FLAG_ETHEREAL) != 0;
	item.sockets     = (flags & FLAG_SOCKETED) != 0 ? items.getStat(unit, STAT_SOCKETS, 0) : 0;
	item.level       = item.gear || item.jewelry ? loot.getItemLevel(unit) : 0;
	for (const int type : std::initializer_list<int> { TYPE_GOLD, TYPE_RUNE, TYPE_GEM, TYPE_ARROWS, TYPE_BOLTS, TYPE_BOOK, TYPE_SCROLL, TYPE_THROWN_POTION, TYPE_KEY, TYPE_LIFE_POTION, TYPE_MANA_POTION, TYPE_REJUVENATION_POTION,
			 TYPE_STAMINA_POTION, TYPE_ANTIDOTE, TYPE_THAWING_POTION }) {
		if (!is(type)) continue;
		item.type = type;
		break;
	}
	if (item.type == TYPE_RUNE) item.rune = static_cast<int>((item.code >> 8 & 0xFF) - '0') * 10 + static_cast<int>((item.code >> 16 & 0xFF) - '0');  // "r08 "
	if (item.type == TYPE_GOLD) item.gold = items.getStat(unit, d2::STAT_GOLD, 0);
	const auto* row = game.getItemRow(unit->row);
	item.quest      = is(TYPE_QUEST) || (row && row[ROW_QUEST_FIELD] != 0);
	return item;
}

inline auto GoodOf(const LootSettings& settings, const Loot& item) -> Loot::Good {
	if (item.quest) return Loot::No;  // the game places them
	if (item.quality == UNIQUE) return Loot::Unique;
	if (item.quality == SET) return Loot::Set;
	return item.rune > 0 && item.rune >= settings.rune ? Loot::Rune : Loot::No;
}

inline auto IsHidden(const LootSettings& settings, const Loot& item) -> bool {
	if (item.type == TYPE_GOLD) return item.gold < settings.gold;
	if (item.quest || item.quality >= SET || item.jewelry || item.ethereal || item.sockets > 0) return false;
	switch (item.type) {
	case TYPE_THROWN_POTION:
	case TYPE_STAMINA_POTION:
	case TYPE_ANTIDOTE:
	case TYPE_THAWING_POTION: return settings.hidden >= HIDE_JUNK;
	case TYPE_ARROWS:
	case TYPE_BOLTS:
	case TYPE_KEY:
	case TYPE_BOOK:
	case TYPE_SCROLL: return settings.hidden >= HIDE_PLAIN;
	default: break;
	}
	if (!item.gear) return false;
	if (item.quality == QUALITY_INFERIOR) return settings.hidden >= HIDE_JUNK;
	return settings.hidden >= (item.quality == MAGIC ? HIDE_MAGIC : HIDE_PLAIN);
}

// The color that replaces the one of the game.
inline auto ColorOf(const Loot& item) -> std::optional<int> {
	switch (item.type) {
	case TYPE_RUNE: return TEXT_ORANGE;
	case TYPE_GEM: return TEXT_DARK_GREEN;
	case TYPE_LIFE_POTION: return TEXT_RED;
	case TYPE_MANA_POTION: return TEXT_BLUE;
	case TYPE_REJUVENATION_POTION: return TEXT_PURPLE;
	default: return std::nullopt;
	}
}

// The name that the game wrote, with a code of three characters for each color.
inline auto StyleName(const LootSettings& settings, const Loot& item, std::wstring name) -> std::wstring {
	if (item.rune > 0) name += L" (" + std::to_wstring(item.rune) + L")";
	std::wstring details;
	const auto   add = [&](const std::wstring& text) { details += (details.empty() ? L"" : L", ") + text; };
	if (settings.details && item.ethereal) add(L"ethereal");
	if (settings.details && item.sockets > 0) add(std::to_wstring(item.sockets) + (item.sockets == 1 ? L" socket" : L" sockets"));
	if (settings.levels && item.level > 0) add(L"level " + std::to_wstring(item.level));
	if (!details.empty()) name += L" [" + details + L"]";
	if (!settings.colors) return name;

	if (const auto color = ColorOf(item)) {
		std::wstring plain;
		for (size_t i = 0; i < name.size(); ++i) {
			if (name[i] == 0xFF && i + 2 < name.size()) i += 2;
			else plain += name[i];
		}
		name = std::wstring { 0xFF, L'c', static_cast<wchar_t>(L'0' + *color) } + plain;
	}
	if (GoodOf(settings, item) != Loot::No) {
		const size_t start = name.size() > 3 && name[0] == 0xFF ? 3 : 0;  // the stars get the color of the name
		name.insert(start, L"*** ");
		name += L" ***";
	}
	return name;
}

// Remembers the good items on the ground, for the message and the automap.
class LootWatch {
public:
	struct Mark {
		Point        place;  // in pixels of the world
		uint32_t     level;
		Loot::Good   good;
		std::wstring name;
	};
	struct Drop {
		d2::Unit*  unit;
		Loot::Good good;
	};

	void Forget() { m_seen.clear(), m_marks.clear(); }

	// Returns the good items that are new. An item that the character carried is not new when it falls.
	auto Update(const LootSettings& settings, const d2::ItemApi& items, const d2::HintApi& game, const d2::LootApi& loot, const d2::DrawApi& draw, d2::Unit* player, d2::Room1* room,
		uint32_t level) -> std::vector<Drop> {
		std::vector<Drop>  drops;
		std::set<uint32_t> here;
		for (auto* unit = items.getFirstItem(player->inventory); unit; unit = items.getNextItem(unit)) {
			m_seen.insert(unit->id);
			m_marks.erase(unit->id);
		}
		for (uint32_t i = 0; i < room->neighborCount; ++i) {
			auto* nearby = room->neighbors[i];
			for (auto* unit = nearby ? nearby->firstUnit : nullptr; unit; unit = unit->nextInRoom) {
				if (unit->type != d2::UNIT_ITEM || (unit->mode != d2::ITEM_ON_GROUND && unit->mode != d2::ITEM_FALLING)) continue;
				const auto good = GoodOf(settings, ReadLoot(items, game, loot, unit));
				if (good == Loot::No) continue;
				here.insert(unit->id);
				m_marks[unit->id] = { { draw.unitX(unit), draw.unitY(unit) }, level, good, ReadName(game, unit) };
				if (m_seen.insert(unit->id).second) drops.push_back({ unit, good });
			}
		}
		// The game forgets the items that are far away. One that is missing close to the character is gone.
		constexpr int CLOSE_X = 320, CLOSE_Y = 200;
		const Point   place = { draw.unitX(player), draw.unitY(player) };
		std::erase_if(m_marks, [&](const auto& entry) {
			const auto& [id, mark] = entry;
			return mark.level == level && !here.contains(id) && std::abs(mark.place.x - place.x) < CLOSE_X && std::abs(mark.place.y - place.y) < CLOSE_Y;
		});
		return drops;
	}

	auto Icons(uint32_t level) const -> std::vector<MapIcon> {
		constexpr Icon       ICONS[] = { {}, { ICON_UNIQUE, MAP_ICON, 108, 78 }, { ICON_SET, MAP_ICON, 132, 125 }, { ICON_RUNE, MAP_ICON, 104, 81 } };  // by Loot::Good
		std::vector<MapIcon> icons;
		for (const auto& [id, mark] : m_marks)
			if (mark.level == level) icons.push_back({ ICONS[mark.good], mark.place, mark.name });
		return icons;
	}

private:
	std::set<uint32_t>       m_seen;   // the ids that need no message
	std::map<uint32_t, Mark> m_marks;  // by id
};

}
