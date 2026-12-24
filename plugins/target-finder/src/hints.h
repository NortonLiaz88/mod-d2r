#pragma once
// Says which items of the backpack to wear, to put in the cube, to keep and to sell. It never touches an item.
#include "backpack.h"
#include "game.h"
#include "potions.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace target_finder {

// Values of the game's tables.
enum Quality { NORMAL = 2, SUPERIOR = 3, MAGIC = 4, SET = 5, RARE = 6, UNIQUE = 7, CRAFTED = 8 };
enum ItemType { TYPE_RING = 10, TYPE_AMULET = 12, TYPE_CHARM = 13, TYPE_GEM = 20, TYPE_QUEST = 39, TYPE_WEAPON = 45, TYPE_ARMOR = 50, TYPE_JEWEL = 58, TYPE_RUNE = 74 };
constexpr uint32_t FLAG_IDENTIFIED = 0x10, FLAG_RUNEWORD = 0x4000000;
constexpr int      STAT_DEFENSE = 31, STAT_MIN_DAMAGE = 21, STAT_TWO_HANDED_MIN_DAMAGE = 23, STAT_SOCKETS = 194, STAT_CLASS_SKILLS = 83;
constexpr size_t   ROW_QUEST_FIELD = 0x12A;
constexpr int      BODY_PLACES     = 11;
constexpr int      SELL            = 1;  // the kind of price

struct Attribute {
	int            stat, shift;
	double         weight;  // how much one point is worth, to compare items
	const wchar_t* name;
};

constexpr Attribute ATTRIBUTES[] = {
	{ 127, 0, 30, L"all skills" }, { STAT_CLASS_SKILLS, 0, 25, L"class skills" }, { 0, 0, 1, L"strength" }, { 2, 0, 1, L"dexterity" },
	{ 3, 0, 1, L"vitality" }, { 1, 0, 0.5, L"energy" }, { 7, 8, 0.5, L"life" }, { 9, 8, 0.3, L"mana" }, { 39, 0, 0.8, L"fire resist" },
	{ 41, 0, 0.8, L"lightning resist" }, { 43, 0, 0.8, L"cold resist" }, { 45, 0, 0.6, L"poison resist" }, { 60, 0, 4, L"life steal" },
	{ 62, 0, 4, L"mana steal" }, { 80, 0, 0.7, L"magic find" }, { 93, 0, 0.8, L"attack speed" }, { 96, 0, 0.8, L"run speed" },
	{ 99, 0, 0.6, L"hit recovery" }, { 105, 0, 1.2, L"cast speed" },
};
constexpr int ATTRIBUTE_COUNT = std::size(ATTRIBUTES);

struct ItemInfo {
	Box          box {};
	uint32_t     quality = NORMAL, type = 0;
	uint32_t     flags   = 0;
	std::wstring name;
	bool         weapon = false, armor = false, jewelry = false, gem = false, rune = false, jewel = false, charm = false, quest = false;
	bool         canWear = false;
	int          place   = 0;  // on the body
	int          sockets = 0, defense = 0, price = 0;
	double       damage  = 0;  // the average of one hit
	int          attributes[ATTRIBUTE_COUNT] {};

	auto IsWearable() const -> bool { return weapon || armor || jewelry; }
	auto Score() const -> double {
		double score = 0;
		for (int i = 0; i < ATTRIBUTE_COUNT; ++i) score += attributes[i] * ATTRIBUTES[i].weight;
		return score;
	}
};

struct Hint {
	enum Group { Wear, Cube, Identify, Keep, Sell, GROUPS };
	Group            group;
	std::wstring     text;    // the name and the reason
	std::vector<Box> places;  // in the backpack
};

struct Recipe {
	uint32_t       item;
	int            count;
	const wchar_t* result;
};

// The upgrades of the cube that need only equal items.
inline auto GetRecipes() -> const std::vector<Recipe>& {
	static const std::vector<Recipe> recipes = [] {
		std::vector<Recipe> list { { ItemCode("rvs "), 3, L"Full Rejuvenation" } };
		constexpr struct {
			uint32_t       codes[4];
			const wchar_t* results[4];
		} GEMS[] = {
			{ { ItemCode("gcv "), ItemCode("gfv "), ItemCode("gsv "), ItemCode("gzv ") }, { L"Flawed Amethyst", L"Amethyst", L"Flawless Amethyst", L"Perfect Amethyst" } },
			{ { ItemCode("gcr "), ItemCode("gfr "), ItemCode("gsr "), ItemCode("glr ") }, { L"Flawed Ruby", L"Ruby", L"Flawless Ruby", L"Perfect Ruby" } },
			{ { ItemCode("gcb "), ItemCode("gfb "), ItemCode("gsb "), ItemCode("glb ") }, { L"Flawed Sapphire", L"Sapphire", L"Flawless Sapphire", L"Perfect Sapphire" } },
			{ { ItemCode("gcy "), ItemCode("gfy "), ItemCode("gsy "), ItemCode("gly ") }, { L"Flawed Topaz", L"Topaz", L"Flawless Topaz", L"Perfect Topaz" } },
			{ { ItemCode("gcg "), ItemCode("gfg "), ItemCode("gsg "), ItemCode("glg ") }, { L"Flawed Emerald", L"Emerald", L"Flawless Emerald", L"Perfect Emerald" } },
			{ { ItemCode("gcw "), ItemCode("gfw "), ItemCode("gsw "), ItemCode("glw ") }, { L"Flawed Diamond", L"Diamond", L"Flawless Diamond", L"Perfect Diamond" } },
			{ { ItemCode("skc "), ItemCode("skf "), ItemCode("sku "), ItemCode("skl ") }, { L"Flawed Skull", L"Skull", L"Flawless Skull", L"Perfect Skull" } },
		};
		for (const auto& gem : GEMS)
			for (int i = 0; i < 4; ++i) list.push_back({ gem.codes[i], 3, gem.results[i] });
		constexpr const wchar_t* RUNES[] = { L"Eld", L"Tir", L"Nef", L"Eth", L"Ith", L"Tal", L"Ral", L"Ort", L"Thul" };  // made from rune 1 to rune 9
		for (int i = 0; i < 9; ++i) list.push_back({ ItemCode("r01 ") + (static_cast<uint32_t>(i) << 16), 3, RUNES[i] });
		return list;
	}();
	return recipes;
}

// The name in one line, without the codes for its colors.
inline auto ReadName(const d2::HintApi& game, d2::Unit* unit) -> std::wstring {
	wchar_t text[256] {};
	game.getName(unit, text, 128);
	text[std::size(text) - 1] = 0;
	std::wstring name;
	for (const wchar_t* c = text; *c; ++c) {
		if (*c == 0xFF && c[1] && c[2]) c += 2;
		else name += *c == L'\n' ? L' ' : *c;
	}
	return name;
}

inline auto ReadItem(const d2::ItemApi& items, const d2::HintApi& game, d2::Unit* player, d2::Unit* unit) -> ItemInfo {
	ItemInfo   info;
	const auto is = [&](int type) { return game.isType(unit, type) != 0; };
	info.box.id   = unit->id;
	info.box.code = items.getCode(unit);
	info.quality  = game.getQuality(unit);
	info.type     = game.getType(unit);
	info.flags    = game.getFlags(unit, 0xFFFFFFFF, 0, "");
	info.weapon   = is(TYPE_WEAPON);
	info.armor    = is(TYPE_ARMOR);
	info.jewelry  = is(TYPE_RING) || is(TYPE_AMULET);
	info.gem      = is(TYPE_GEM);
	info.rune     = is(TYPE_RUNE);
	info.jewel    = is(TYPE_JEWEL);
	info.charm    = is(TYPE_CHARM);
	const auto* row = game.getItemRow(unit->row);
	info.quest      = is(TYPE_QUEST) || (row && row[ROW_QUEST_FIELD] != 0);
	info.name       = ReadName(game, unit);

	uint8_t first = 0, second = 0;
	game.getBodyPlaces(unit, &first, &second);
	info.place   = first < BODY_PLACES ? first : 0;
	info.canWear = info.IsWearable() && game.canWear(unit, player, 0, nullptr, nullptr, nullptr) != 0;
	info.sockets = items.getStat(unit, STAT_SOCKETS, 0);
	info.defense = items.getStat(unit, STAT_DEFENSE, 0);
	for (const int stat : { STAT_MIN_DAMAGE, STAT_TWO_HANDED_MIN_DAMAGE })  // the most follows the least
		info.damage = std::max(info.damage, (items.getStat(unit, stat, 0) + items.getStat(unit, stat + 1, 0)) / 2.0);
	for (int i = 0; i < ATTRIBUTE_COUNT; ++i) {
		const auto& attribute = ATTRIBUTES[i];
		const int   layer     = attribute.stat == STAT_CLASS_SKILLS ? static_cast<int>(player->row) : 0;
		info.attributes[i]    = items.getStat(unit, attribute.stat, layer) >> attribute.shift;
	}
	return info;
}

// The price that a merchant of this act pays, without the discounts that quests give.
inline auto ReadPrice(const d2::HintApi& game, d2::Unit* player, d2::Unit* item, uint32_t level) -> int {
	static constexpr uint8_t NO_QUESTS[256] {};
	static constexpr d2::QuestLog QUESTS { NO_QUESTS };
	constexpr struct {
		uint32_t firstLevel, merchant;  // the row of monstats.txt
	} MERCHANTS[] = { { 109, 511 }, { 103, 257 }, { 75, 253 }, { 40, 178 }, { 0, 154 } };
	for (const auto& [firstLevel, merchant] : MERCHANTS)
		if (level >= firstLevel) return game.getPrice(player, item, std::min<int>(*game.difficulty, 2), &QUESTS, merchant, SELL);
	return 0;
}

// "+15 life, -10 fire resist": the differences that matter most.
inline auto DescribeAttributes(const ItemInfo& item, const ItemInfo* worn, size_t most) -> std::wstring {
	std::vector<std::pair<double, std::wstring>> parts;
	for (int i = 0; i < ATTRIBUTE_COUNT; ++i) {
		const int change = item.attributes[i] - (worn ? worn->attributes[i] : 0);
		if (change == 0) continue;
		wchar_t text[48];
		swprintf(text, std::size(text), L"%+d %ls", change, ATTRIBUTES[i].name);
		parts.emplace_back(-std::abs(change * ATTRIBUTES[i].weight), text);
	}
	std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	std::wstring result;
	for (size_t i = 0; i < std::min(most, parts.size()); ++i) result += (i ? L", " : L"") + parts[i].second;
	return result;
}

constexpr double GOOD_SCORE = 50;  // a magic or rare item with this score is worth keeping

// Compares with the item in use. Returns the reason to change, or nothing.
inline auto CompareWithWorn(const ItemInfo& item, const std::vector<ItemInfo>& worn) -> std::wstring {
	if (!item.canWear || !item.IsWearable() || item.place == 0) return {};
	const ItemInfo* current = nullptr;
	for (const auto& other : worn) {
		const bool samePlace = item.weapon ? other.weapon : !other.weapon && other.place == item.place;
		if (samePlace && (!current || other.Score() < current->Score())) current = &other;  // of two rings, the worse one
	}
	if (!current) return item.weapon ? std::wstring {} : L"nothing worn there";
	// The damage of another kind of weapon says little: a sorceress does not hit with the staff.
	if (item.weapon && item.type != current->type) return {};
	const double main = item.weapon ? item.damage : item.defense, mainNow = item.weapon ? current->damage : current->defense;
	const double score = item.Score(), scoreNow = current->Score();
	const bool   better = (main > mainNow && score >= scoreNow) || score > scoreNow * 1.2 + 5;
	if (!better) return {};
	std::wstring reason;
	if (!item.jewelry && main != mainNow) {
		wchar_t text[64];
		swprintf(text, std::size(text), L"%ls %.0f, now %.0f", item.weapon ? L"damage" : L"defense", main, mainNow);
		reason = text;
	}
	const auto changes = DescribeAttributes(item, current, 3);
	return reason + (!reason.empty() && !changes.empty() ? L"; " : L"") + changes;
}

// Owned counts the items of the backpack, the stash and the cube by their code.
inline auto MakeHints(const std::vector<ItemInfo>& backpack, const std::map<uint32_t, int>& owned, const std::vector<ItemInfo>& worn) -> std::vector<Hint> {
	std::vector<Hint> hints;
	const auto        add = [&](Hint::Group group, const ItemInfo& item, const std::wstring& reason) {
		const auto text = item.name + L": " + reason;
		for (auto& hint : hints)
			if (hint.group == group && hint.text == text) return hint.places.push_back(item.box);
		hints.push_back({ group, text, { item.box } });
	};
	const auto numbered = [](const wchar_t* format, int number, const wchar_t* text = L"") {
		wchar_t result[96];
		swprintf(result, std::size(result), format, number, text);
		return std::wstring(result);
	};
	const bool hasCube = owned.contains(ItemCode("box "));
	for (const auto& item : backpack) {
		const auto& recipes = GetRecipes();
		const auto  recipe  = std::find_if(recipes.begin(), recipes.end(), [&](const Recipe& each) { return each.item == item.box.code; });
		if (recipe != recipes.end()) {
			const auto found = owned.find(item.box.code);
			const int  count = found == owned.end() ? 0 : found->second;
			if (count >= recipe->count) add(Hint::Cube, item, numbered(hasCube ? L"%d make 1 %ls" : L"%d make 1 %ls (needs the cube)", recipe->count, recipe->result));
			else if (item.gem || item.rune) add(Hint::Keep, item, numbered(L"%d more for ", recipe->count - count) + recipe->result);
			continue;
		}
		if (item.quest) continue;
		if (item.gem || item.rune || item.jewel || item.charm) {
			const bool unknown = item.quality >= MAGIC && !(item.flags & FLAG_IDENTIFIED);
			add(unknown ? Hint::Identify : Hint::Keep, item, unknown ? L"identify it first" : item.gem ? L"perfect gem" : item.rune ? L"rune" : item.jewel ? L"jewel" : L"charm");
			continue;
		}
		if (!item.IsWearable()) continue;
		if (item.quality >= MAGIC && !(item.flags & FLAG_IDENTIFIED)) {
			add(Hint::Identify, item, L"identify it first");
			continue;
		}
		if (const auto reason = CompareWithWorn(item, worn); !reason.empty()) {
			add(Hint::Wear, item, reason);
			continue;
		}
		const auto attributes = DescribeAttributes(item, nullptr, 3);
		if (item.quality == UNIQUE) add(Hint::Keep, item, L"unique");
		else if (item.quality == SET) add(Hint::Keep, item, L"set item");
		else if (item.quality == CRAFTED) add(Hint::Keep, item, L"crafted");
		else if (item.flags & FLAG_RUNEWORD) add(Hint::Keep, item, L"rune word");
		else if (item.quality <= SUPERIOR && item.sockets > 0) add(Hint::Keep, item, numbered(item.sockets == 1 ? L"%d socket%ls" : L"%d sockets%ls", item.sockets));
		else if (item.Score() >= GOOD_SCORE) add(Hint::Keep, item, attributes);
		else add(Hint::Sell, item, numbered(L"%d gold", item.price) + (attributes.empty() ? L"" : L"; ") + attributes);
	}
	std::stable_sort(hints.begin(), hints.end(), [](const Hint& a, const Hint& b) { return a.group < b.group; });
	return hints;
}

inline auto ReadHints(const d2::ItemApi& items, const d2::HintApi& game, d2::Unit* player, uint32_t level) -> std::vector<Hint> {
	auto*                   inventory = player->inventory;
	auto                    layout    = ReadLayout(inventory);
	std::vector<ItemInfo>   backpack, worn;
	std::map<uint32_t, int> owned;
	for (auto* unit = items.getFirstItem(inventory); unit; unit = items.getNextItem(unit)) {
		if (unit->type != d2::UNIT_ITEM || unit->mode != d2::ITEM_STORED) continue;
		const auto page = items.getPage(unit);
		if (page != d2::PAGE_BACKPACK && page != d2::PAGE_STASH && page != d2::PAGE_CUBE) continue;
		++owned[items.getCode(unit)];
		const auto* box = page == d2::PAGE_BACKPACK ? layout.Find(unit->id) : nullptr;
		if (!box) continue;
		auto info     = ReadItem(items, game, player, unit);
		info.box      = *box;
		info.box.code = items.getCode(unit);
		if (info.IsWearable() && !info.quest) info.price = ReadPrice(game, player, unit, level);
		backpack.push_back(std::move(info));
	}
	for (int place = 1; place < BODY_PLACES; ++place)
		if (auto* unit = items.getWornItem(inventory, place)) {
			worn.push_back(ReadItem(items, game, player, unit));
			if (worn.back().jewelry && place == 7) worn.back().place = 6;  // both rings count as the same place
		}
	return MakeHints(backpack, owned, worn);
}

struct HintStyle {
	const wchar_t* title;
	int            textColor, lineColor;
};
constexpr HintStyle HINT_STYLES[] = {
	{ L"WEAR", 2, 132 }, { L"CUBE", 3, 153 }, { L"IDENTIFY FIRST", 11, 155 }, { L"KEEP", 4, 108 }, { L"SELL", 1, 98 },
};
static_assert(std::size(HINT_STYLES) == Hint::GROUPS);

// Frames the items in the open backpack, and lists the reasons in the left half of the screen when no panel is there.
inline void DrawHints(const d2::DrawApi& draw, const d2::HintApi& game, const std::vector<Hint>& hints, bool withList) {
	const auto& grid = *game.backpack;
	for (const auto& hint : hints) {
		for (const auto& box : hint.places) {
			const int left = grid.left + box.x * grid.squareWidth + 1, top = grid.top + box.y * grid.squareHeight + 1;
			const int right = left + box.width * grid.squareWidth - 3, bottom = top + box.height * grid.squareHeight - 3;
			for (int i = 0; i < 2; ++i) {
				const int color = HINT_STYLES[hint.group].lineColor;
				draw.line(left + i, top + i, right - i, top + i, color, 0xFF);
				draw.line(left + i, bottom - i, right - i, bottom - i, color, 0xFF);
				draw.line(left + i, top + i, left + i, bottom - i, color, 0xFF);
				draw.line(right - i, top + i, right - i, bottom - i, color, 0xFF);
			}
		}
	}
	if (!withList) return;

	struct Line {
		std::wstring text;
		int          color;
	};
	constexpr int     LEFT = 6, TOP = 6, LINE = 14, TEXT_WHITE = 0;
	const int         width = *draw.screenWidth / 2 - 2 * LEFT;
	const size_t      most  = (*draw.screenHeight - 140 - TOP) / LINE;
	std::vector<Line> lines;
	const int         font = draw.setFont(6);
	int               last = -1;
	for (const auto& hint : hints) {
		if (hint.group != last) lines.push_back({ HINT_STYLES[hint.group].title, HINT_STYLES[hint.group].textColor });
		last      = hint.group;
		auto text = hint.text;
		if (hint.places.size() > 1) text = std::to_wstring(hint.places.size()) + L"x " + text;
		while (text.size() > 4 && draw.textWidth(text.c_str()) > width - 14) text.replace(text.size() - (text.ends_with(L"...") ? 4 : 1), std::wstring::npos, L"...");
		lines.push_back({ text, TEXT_WHITE });
	}
	if (lines.empty()) lines.push_back({ L"No hints for these items.", TEXT_WHITE });
	if (lines.size() > most) {
		lines.resize(most - 1);
		lines.push_back({ L"... and more", TEXT_WHITE });
	}
	game.box(LEFT - 4, TOP - 4, LEFT + width, TOP + static_cast<int>(lines.size()) * LINE + 6, 0, 1);
	int y = TOP + LINE;
	for (const auto& line : lines) {
		draw.text(line.text.c_str(), line.color == TEXT_WHITE ? LEFT + 8 : LEFT, y, line.color, 0);
		y += LINE;
	}
	draw.setFont(font);
}

}
