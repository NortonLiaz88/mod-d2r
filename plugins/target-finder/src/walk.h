#pragma once
// Finds the way on foot between two points of an area, around walls and water.
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <queue>
#include <vector>

namespace target_finder {

struct Point {
	int x, y;
};

constexpr double METERS_PER_SUBTILE = 0.61;

inline auto DistanceInMeters(Point from, Point to) -> double {
	return std::hypot(to.x - from.x, to.y - from.y) * METERS_PER_SUBTILE;
}

// Which subtiles of a whole area can be walked on.
class WalkMap {
public:
	void Clear() { *this = WalkMap(); }

	// Copies a room, because the game unloads it when the player is far away.
	void Add(const d2::Collision& room) {
		if (!room.flags || room.width <= 0 || room.height <= 0) return;
		Piece piece { room.x, room.y, room.width, room.height, {} };
		piece.open.resize(static_cast<size_t>(room.width) * room.height);
		for (size_t i = 0; i < piece.open.size(); ++i) piece.open[i] = (room.flags[i] & d2::BLOCKS_WALKING) == 0;
		m_pieces.push_back(std::move(piece));
	}

	// Joins the rooms. Call it once, after the last room.
	void Finish() {
		if (m_pieces.empty()) return;
		int right = INT32_MIN, bottom = INT32_MIN;
		m_x = m_y = INT32_MAX;
		for (const auto& piece : m_pieces) {
			m_x    = std::min(m_x, piece.x);
			m_y    = std::min(m_y, piece.y);
			right  = std::max(right, piece.x + piece.width);
			bottom = std::max(bottom, piece.y + piece.height);
		}
		if (static_cast<int64_t>(right - m_x) * (bottom - m_y) <= MAX_CELLS) {
			m_width  = right - m_x;
			m_height = bottom - m_y;
			m_open.assign(static_cast<size_t>(m_width) * m_height, 0);
			for (const auto& piece : m_pieces)
				for (int y = 0; y < piece.height; ++y)
					std::copy_n(piece.open.begin() + static_cast<ptrdiff_t>(y) * piece.width, piece.width, m_open.begin() + Index({ piece.x, piece.y + y }));
		}
		m_pieces.clear();
	}

	auto Has(Point p) const -> bool { return p.x >= m_x && p.y >= m_y && p.x < m_x + m_width && p.y < m_y + m_height; }
	auto IsOpen(Point p) const -> bool { return Has(p) && m_open[Index(p)] != 0; }
	auto Index(Point p) const -> size_t { return static_cast<size_t>(p.y - m_y) * m_width + (p.x - m_x); }
	auto Size() const -> size_t { return m_open.size(); }

	// The character is wider than one subtile, so it keeps away from walls where it can.
	auto IsNarrow(Point p) const -> bool {
		for (int y = -1; y <= 1; ++y)
			for (int x = -1; x <= 1; ++x)
				if (!IsOpen({ p.x + x, p.y + y })) return true;
		return false;
	}

	// True if a straight walk between the points crosses no wall.
	auto IsStraight(Point from, Point to) const -> bool {
		const int steps = 2 * std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
		for (int i = 1; i < steps; ++i) {
			const double part = static_cast<double>(i) / steps;
			const Point  p { static_cast<int>(std::lround(from.x + (to.x - from.x) * part)), static_cast<int>(std::lround(from.y + (to.y - from.y) * part)) };
			if (!IsOpen(p)) return false;
		}
		return true;
	}

private:
	struct Piece {
		int                  x, y, width, height;
		std::vector<uint8_t> open;
	};

	static constexpr int64_t MAX_CELLS = 4'000'000;

	std::vector<Piece>   m_pieces;
	int                  m_x = 0, m_y = 0, m_width = 0, m_height = 0;
	std::vector<uint8_t> m_open;
};

struct Path {
	std::vector<Point> corners;  // from the player to the target; empty if there is no way
	double             meters = 0;
};

constexpr int TARGET_REACH = 12;  // targets can be inside a wall or an object, in subtiles
constexpr int PLAYER_REACH = 4;

// Knows the way from every point of the area to one target.
class Guide {
public:
	// Does the slow part once for each target.
	void SetTarget(const WalkMap& map, Point target) {
		m_costs.assign(map.Size(), UNKNOWN);
		m_target = target;
		m_start  = { INT32_MIN, INT32_MIN };
		m_path   = {};

		using Step = std::pair<int, Point>;
		const auto later = [](const Step& a, const Step& b) { return a.first > b.first; };
		std::priority_queue<Step, std::vector<Step>, decltype(later)> open(later);
		const auto reach = [&](Point p, int cost) {
			if (cost >= m_costs[map.Index(p)]) return;
			m_costs[map.Index(p)] = cost;
			open.push({ cost, p });
		};
		Point start;
		if (!FindNear(target, TARGET_REACH, [&](Point p) { return map.IsOpen(p); }, start)) return;
		reach(start, 0);
		while (!open.empty()) {
			const auto [cost, p] = open.top();
			open.pop();
			if (cost > m_costs[map.Index(p)]) continue;
			for (const auto& step : STEPS) {
				const Point next { p.x + step.x, p.y + step.y };
				if (!CanStep(map, p, step)) continue;
				const int length = step.x != 0 && step.y != 0 ? 7 : 5;
				reach(next, cost + length * (map.IsNarrow(next) ? 3 : 1));
			}
		}
	}

	// Fast enough for every frame.
	auto From(const WalkMap& map, Point player) -> const Path& {
		if (player.x == m_start.x && player.y == m_start.y) return m_path;
		m_start = player;
		m_path  = {};
		Point p;
		if (!FindNear(player, PLAYER_REACH, [&](Point q) { return map.IsOpen(q) && m_costs[map.Index(q)] != UNKNOWN; }, p)) return m_path;

		std::vector<Point> cells { p };
		while (m_costs[map.Index(p)] > 0) {
			Point best = p;
			for (const auto& step : STEPS) {
				const Point next { p.x + step.x, p.y + step.y };
				if (CanStep(map, p, step) && m_costs[map.Index(next)] < m_costs[map.Index(best)]) best = next;
			}
			if (best.x == p.x && best.y == p.y) break;
			p = best;
			cells.push_back(p);
		}
		// Keep only the points where the way turns.
		m_path.corners.push_back(player);
		size_t anchor = 0;
		for (size_t i = 1; i < cells.size(); ++i) {
			if (i - anchor <= LONGEST_LINE && map.IsStraight(cells[anchor], cells[i])) continue;
			anchor = i - 1;
			m_path.corners.push_back(cells[anchor]);
		}
		m_path.corners.push_back(cells.back());
		if (cells.back().x != m_target.x || cells.back().y != m_target.y) m_path.corners.push_back(m_target);
		for (size_t i = 1; i < m_path.corners.size(); ++i) m_path.meters += DistanceInMeters(m_path.corners[i - 1], m_path.corners[i]);
		return m_path;
	}

private:
	static constexpr int    UNKNOWN      = INT32_MAX;
	static constexpr size_t LONGEST_LINE = 80;  // keeps the search for turns fast
	static constexpr Point STEPS[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };

	// A diagonal step must not cut the corner of a wall.
	static auto CanStep(const WalkMap& map, Point p, Point step) -> bool {
		return map.IsOpen({ p.x + step.x, p.y + step.y }) && map.IsOpen({ p.x + step.x, p.y }) && map.IsOpen({ p.x, p.y + step.y });
	}

	template <typename Test>
	static auto FindNear(Point center, int reach, Test test, Point& found) -> bool {
		int best = INT32_MAX;
		for (int y = -reach; y <= reach; ++y) {
			for (int x = -reach; x <= reach; ++x) {
				if (x * x + y * y >= best || !test(Point { center.x + x, center.y + y })) continue;
				best  = x * x + y * y;
				found = { center.x + x, center.y + y };
			}
		}
		return best != INT32_MAX;
	}

	std::vector<int> m_costs;
	Point            m_target {}, m_start {};
	Path             m_path;
};

}
