#pragma once
// Makes the stamina of the player last longer.
#include <algorithm>
#include <cstdint>

namespace target_finder {

constexpr int STAMINA_CHOICES = 5;

struct StaminaSaver {
	static constexpr int TIMES[STAMINA_CHOICES] = { 1, 2, 3, 5, 0 };  // how many times longer it lasts; 0 is without end

	int choice = 2;

	// The change of the stamina for one step of a run, given the one of the game. Both are zero or less.
	auto Reduce(int change) -> int {
		const int times = TIMES[std::clamp(choice, 0, STAMINA_CHOICES - 1)];
		if (times == 0 || change >= 0) return std::max(change, 0);
		m_rest += change;
		const int part = m_rest / times;
		m_rest %= times;
		return part;
	}

private:
	int m_rest = 0;  // what the division left for the next step
};

}
