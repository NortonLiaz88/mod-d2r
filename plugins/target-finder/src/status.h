#pragma once
// Lines of text over the left end of the bar: the area with its level, and the experience of the character.
#include "arrow.h"

#include <string>
#include <vector>

namespace target_finder {

struct StatusSettings {
	bool numbers    = true;  // the numbers of life and mana that the game shows over the globes
	bool area       = true;
	bool experience = true;
	bool potions    = true;  // how many potions the character carries
};

constexpr int STATUS_X = 10, STATUS_BOTTOM = 118;  // over the globe of life

// "1234567" becomes "1,234,567".
inline auto GroupDigits(uint32_t number) -> std::wstring {
	auto text = std::to_wstring(number);
	for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) text.insert(static_cast<size_t>(i), L",");
	return text;
}

inline auto AreaText(const uint8_t* levelRow, int difficulty) -> std::wstring {
	if (!levelRow) return {};
	wchar_t  name[40] {};
	uint16_t level = 0;
	memcpy(name, levelRow + d2::LEVEL_NAME_FIELD, sizeof(name) - sizeof(wchar_t));
	memcpy(&level, levelRow + d2::LEVEL_MONSTERS_FIELD + sizeof(level) * std::clamp(difficulty, 0, 2), sizeof(level));
	std::wstring text = name;
	if (level > 0) text += L", area level " + std::to_wstring(level);  // towns have none
	return text;
}

inline auto ExperienceText(const d2::StatusApi& game, const d2::ItemApi& items, d2::Unit* player) -> std::wstring {
	const int  character = static_cast<int>(player->row), level = items.getStat(player, d2::STAT_LEVEL, 0);
	const auto text = L"Level " + std::to_wstring(level);
	if (level < 1 || level >= static_cast<int>(game.getMaxLevel(character))) return text;
	const uint32_t now = static_cast<uint32_t>(items.getStat(player, d2::STAT_EXPERIENCE, 0));
	const uint32_t start = game.getExperience(character, level - 1), end = game.getExperience(character, level);
	if (end <= start || now < start || now >= end) return text;
	const auto tenths = static_cast<uint32_t>(static_cast<uint64_t>(now - start) * 1000 / (end - start));
	return text + L": " + std::to_wstring(tenths / 10) + L"." + std::to_wstring(tenths % 10) + L"%, " + GroupDigits(end - now) + L" to go";
}

// The last line is just over the line of the potions.
inline void DrawStatus(const d2::DrawApi& draw, const std::vector<std::wstring>& lines) {
	const int font = draw.setFont(FONT);
	int       y    = *draw.screenHeight - STATUS_BOTTOM - LINE_HEIGHT * static_cast<int>(lines.size());
	for (const auto& line : lines) {
		draw.text(line.c_str(), STATUS_X, y, TEXT_WHITE, 0);
		y += LINE_HEIGHT;
	}
	draw.setFont(font);
}

}
