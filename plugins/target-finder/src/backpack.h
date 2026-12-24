#pragma once
// Moves the items of the backpack to join the free squares.
#include "game.h"

#include <algorithm>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

namespace target_finder {

struct Box {  // an item and its place, in squares
	uint32_t id, code;
	int      x, y, width, height;

	auto Covers(int column, int row) const -> bool { return column >= x && column < x + width && row >= y && row < y + height; }
	auto Overlaps(const Box& other) const -> bool {
		return x < other.x + other.width && other.x < x + width && y < other.y + other.height && other.y < y + height;
	}
	auto operator==(const Box&) const -> bool = default;
};

struct BoxMove {
	uint32_t id;
	int      x, y;
};

struct Layout {
	int              width = 0, height = 0;
	std::vector<Box> boxes;

	auto IsFree(const Box& place, uint32_t ignoredId = 0) const -> bool {
		if (place.x < 0 || place.y < 0 || place.x + place.width > width || place.y + place.height > height) return false;
		return std::none_of(boxes.begin(), boxes.end(), [&](const Box& box) { return box.id != ignoredId && box.Overlaps(place); });
	}
	auto Find(uint32_t id) -> Box* {
		const auto found = std::find_if(boxes.begin(), boxes.end(), [&](const Box& box) { return box.id == id; });
		return found == boxes.end() ? nullptr : &*found;
	}
};

inline auto ReadLayout(const d2::Inventory* inventory) -> Layout {
	Layout layout;
	if (!inventory || !inventory->grids || inventory->gridCount <= d2::BACKPACK_GRID) return layout;
	const auto& grid = inventory->grids[d2::BACKPACK_GRID];
	if (!grid.items) return layout;
	layout.width  = grid.width;
	layout.height = grid.height;
	for (int y = 0; y < layout.height; ++y) {
		for (int x = 0; x < layout.width; ++x) {
			const auto* item = grid.items[y * layout.width + x];
			if (!item) continue;
			if (auto* box = layout.Find(item->id)) {
				box->width  = std::max(box->width, x - box->x + 1);
				box->height = std::max(box->height, y - box->y + 1);
			} else {
				layout.boxes.push_back({ item->id, item->row, x, y, 1, 1 });
			}
		}
	}
	return layout;
}

// How many items of each size still fit, from the largest size to the smallest. More is better.
inline auto MeasureFreeSpace(const Layout& layout) -> std::vector<int> {
	constexpr int    SIZES[][2] = { { 2, 4 }, { 2, 3 }, { 2, 2 }, { 1, 4 }, { 1, 3 }, { 2, 1 }, { 1, 2 } };
	std::vector<int> counts;
	for (const auto& [width, height] : SIZES) {
		auto filled = layout;
		int  count  = 0;
		for (int x = 0; x < layout.width; ++x) {
			for (int y = 0; y < layout.height; ++y) {
				const Box place { UINT32_MAX, 0, x, y, width, height };
				if (!filled.IsFree(place)) continue;
				filled.boxes.push_back(place);
				++count;
			}
		}
		counts.push_back(count);
	}
	return counts;
}

// Gives each box a new place, large boxes first. Returns nothing when they do not fit in this order.
inline auto Pack(const Layout& layout, int order, bool byRows, bool fromRight) -> std::optional<Layout> {
	auto boxes = layout.boxes;
	std::stable_sort(boxes.begin(), boxes.end(), [order](const Box& a, const Box& b) {
		const auto key = [order](const Box& box) {
			const int area = box.width * box.height;
			return order == 0 ? std::tuple { -box.height, -box.width, box.code } : order == 1 ? std::tuple { -area, -box.height, box.code } : std::tuple { -box.width, -box.height, box.code };
		};
		return key(a) < key(b);
	});
	Layout    packed { layout.width, layout.height, {} };
	const int squares = layout.width * layout.height;
	for (auto box : boxes) {
		bool placed = false;
		for (int i = 0; i < squares && !placed; ++i) {
			box.x  = byRows ? i % layout.width : i / layout.height;
			box.y  = byRows ? i / layout.width : i % layout.height;
			if (fromRight) box.x = layout.width - box.width - box.x;
			placed = packed.IsFree(box);
		}
		if (!placed) return std::nullopt;
		packed.boxes.push_back(box);
	}
	// Equal items can swap their places, so the ones that already are in such a place stay.
	for (auto& box : packed.boxes) {
		for (const auto& old : layout.boxes) {
			if (old.code != box.code || old.x != box.x || old.y != box.y || old.width != box.width || old.height != box.height || old.id == box.id) continue;
			std::swap(packed.Find(old.id)->id, box.id);
			break;
		}
	}
	return packed;
}

// The moves from one layout to the other. Each one goes to free squares. Returns nothing when there is no room to move.
inline auto FindMoves(Layout layout, const Layout& wanted) -> std::optional<std::vector<BoxMove>> {
	std::vector<BoxMove>       moves;
	std::set<std::vector<int>> seen;
	const auto                 move = [&](Box& box, int x, int y) {
		box.x = x;
		box.y = y;
		moves.push_back({ box.id, x, y });
	};
	const auto moveToWantedPlace = [&] {
		for (const auto& target : wanted.boxes) {
			auto* box = layout.Find(target.id);
			if (*box == target || !layout.IsFree(target, target.id)) continue;
			move(*box, target.x, target.y);
			return true;
		}
		return false;
	};
	const auto makeRoom = [&] {
		for (const auto& target : wanted.boxes) {
			if (*layout.Find(target.id) == target) continue;
			for (auto& box : layout.boxes) {
				if (box.id == target.id || !box.Overlaps(target)) continue;
				const Box old = box;
				for (int i = 0; i < layout.width * layout.height; ++i) {
					Box place = old;
					place.x   = layout.width - 1 - i / layout.height;
					place.y   = i % layout.height;
					if (place.Overlaps(target) || !layout.IsFree(place, old.id)) continue;
					box = place;
					std::vector<int> positions;
					for (const auto& each : layout.boxes) positions.push_back(each.y * layout.width + each.x);
					if (seen.insert(positions).second) {
						move(box, place.x, place.y);
						return true;
					}
					box = old;
				}
			}
		}
		return false;
	};
	constexpr size_t MOST_MOVES = 120;
	while (moves.size() < MOST_MOVES) {
		if (moveToWantedPlace()) continue;
		const bool done = std::all_of(wanted.boxes.begin(), wanted.boxes.end(), [&](const Box& target) { return *layout.Find(target.id) == target; });
		if (done) return moves;
		if (!makeRoom()) return std::nullopt;
	}
	return std::nullopt;
}

// The moves that leave the most useful free space, or none when the backpack is as good as it gets.
inline auto PlanBackpack(const Layout& layout) -> std::vector<BoxMove> {
	auto                 best = MeasureFreeSpace(layout);
	std::vector<BoxMove> plan;
	for (int variant = 0; variant < 4; ++variant) {
		for (int order = 0; order < 3; ++order) {
			const auto packed = Pack(layout, order, (variant & 1) != 0, (variant & 2) != 0);
			if (!packed) continue;
			auto space = MeasureFreeSpace(*packed);
			if (space < best || (space == best && plan.empty())) continue;
			auto moves = FindMoves(layout, *packed);
			if (!moves || moves->empty() || (space == best && moves->size() >= plan.size())) continue;
			best = std::move(space);
			plan = std::move(*moves);
		}
	}
	return plan;
}

// Does the moves one at a time, with the same commands as the player's clicks.
class BackpackSorter {
public:
	enum class Result { Busy, Done, Stopped };

	// Returns the number of moves.
	auto Start(const d2::Inventory* inventory, uint32_t now) -> int {
		if (IsActive()) return static_cast<int>(m_moves.size() - m_next);
		m_replans = 0;
		return Plan(ReadLayout(inventory), now);
	}

	void Stop() { *this = {}; }

	auto IsActive() const -> bool { return m_next < m_moves.size(); }
	auto IsHolding() const -> bool { return IsActive() && m_step != Step::Take; }

	auto Update(const d2::ItemApi& game, d2::Unit* player, bool mousePressed, uint32_t now) -> Result {
		if (!player || !player->inventory || !IsActive()) return Finish(Result::Stopped);
		auto*       inventory = player->inventory;
		auto*       cursor    = game.getCursorItem(inventory);
		auto        layout    = ReadLayout(inventory);
		const auto& move      = m_moves[m_next];
		const auto  elapsed   = now - m_stepStart;

		if (m_step == Step::Take) {
			const bool blocked = std::any_of(std::begin(d2::PANELS), std::end(d2::PANELS), [&](int panel) { return panel != d2::PANEL_INVENTORY && game.panels[panel] != 0; });
			const auto* box    = layout.Find(move.id);
			if (cursor || mousePressed || blocked) return elapsed < MAX_PAUSE ? Result::Busy : Finish(Result::Stopped);
			Box place = box ? *box : Box {};
			place.x   = move.x;
			place.y   = move.y;
			if (!box || !layout.IsFree(place, move.id)) {  // something else changed the backpack
				if (++m_replans > MAX_REPLANS) return Finish(Result::Stopped);
				return Plan(layout, now) > 0 ? Result::Busy : Finish(Result::Done);
			}
			m_from = *box;
			game.sendId(d2::COMMAND_HOLD_FROM_BACKPACK, move.id);
			SetStep(Step::Wait, now);
			return Result::Busy;
		}
		if (cursor && cursor->id == move.id) {
			if (m_step == Step::Wait) {
				SetStep(Step::Place, now);
				m_tries = 0;
			} else if (elapsed < PLACE_WAIT) {
				return Result::Busy;
			}
			if (m_tries >= 2 * PLACE_TRIES) return Finish(Result::Stopped);  // the player can place it
			const bool back = m_tries >= PLACE_TRIES;                        // it can go back to where it was
			game.sendIdAndPlace(d2::COMMAND_PLACE_IN_BACKPACK, move.id, back ? m_from.x : move.x, back ? m_from.y : move.y, d2::PAGE_BACKPACK);
			++m_tries;
			m_stepStart = now;
			return Result::Busy;
		}
		const auto* box = layout.Find(move.id);
		if (m_step == Step::Place && box) {
			if (box->x != move.x || box->y != move.y) return Finish(Result::Stopped);
			++m_next;
			SetStep(Step::Take, now);
			return IsActive() ? Result::Busy : Finish(Result::Done);
		}
		return elapsed < MAX_WAIT ? Result::Busy : Finish(Result::Stopped);
	}

private:
	enum class Step { Take, Wait, Place };

	static constexpr uint32_t MAX_WAIT    = 1500;   // milliseconds for the game to do one step
	static constexpr uint32_t PLACE_WAIT  = 400;    // before it tries again
	static constexpr uint32_t MAX_PAUSE   = 15000;  // while the player does something else
	static constexpr int      PLACE_TRIES = 3;
	static constexpr int      MAX_REPLANS = 3;

	std::vector<BoxMove> m_moves;
	size_t               m_next      = 0;
	Step                 m_step      = Step::Take;
	uint32_t             m_stepStart = 0;
	int                  m_tries = 0, m_replans = 0;
	Box                  m_from {};

	void SetStep(Step step, uint32_t now) {
		m_step      = step;
		m_stepStart = now;
	}

	auto Plan(const Layout& layout, uint32_t now) -> int {
		m_moves = PlanBackpack(layout);
		m_next  = 0;
		SetStep(Step::Take, now);
		return static_cast<int>(m_moves.size());
	}

	auto Finish(Result result) -> Result {
		Stop();
		return result;
	}
};

}
