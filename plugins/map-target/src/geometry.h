#pragma once
// Pure math for the Map Target plugin. Independent of the game and the SDK.
#include <cmath>

namespace map_target {

struct Vec {
	float x = 0, y = 0;
};

inline auto operator+(Vec a, Vec b) -> Vec { return { a.x + b.x, a.y + b.y }; }
inline auto operator-(Vec a, Vec b) -> Vec { return { a.x - b.x, a.y - b.y }; }
inline auto operator*(Vec a, float k) -> Vec { return { a.x * k, a.y * k }; }
inline auto Length(Vec v) -> float { return std::sqrt(v.x * v.x + v.y * v.y); }

struct Bounds {
	float left = 0, top = 0, right = 0, bottom = 0;
	[[nodiscard]] auto Contains(Vec p) const -> bool { return p.x >= left && p.x <= right && p.y >= top && p.y <= bottom; }
};

// The SDK projects world -> automap but not the reverse. The projection is linear,
// so three samples invert it: the origin and one step along each world axis.
inline auto AutomapToWorld(Vec worldOrigin, float step, Vec mapOrigin, Vec mapStepX, Vec mapStepY, Vec point, Vec& world) -> bool {
	const Vec   ex  = mapStepX - mapOrigin;
	const Vec   ey  = mapStepY - mapOrigin;
	const float det = ex.x * ey.y - ex.y * ey.x;
	if (!std::isfinite(det) || std::fabs(det) < 1e-4F) return false;
	const Vec d = point - mapOrigin;
	world       = worldOrigin + Vec { (d.x * ey.y - d.y * ey.x) / det, (ex.x * d.y - ex.y * d.x) / det } * step;
	return std::isfinite(world.x) && std::isfinite(world.y);
}

// Finds where the ray from `center` along `direction` meets the edge of `bounds`.
inline auto PointOnEdge(const Bounds& bounds, Vec center, Vec direction, Vec& point) -> bool {
	const float n = Length(direction);
	if (!std::isfinite(n) || n < 1e-4F) return false;
	if (!bounds.Contains(center)) center = { (bounds.left + bounds.right) * 0.5F, (bounds.top + bounds.bottom) * 0.5F };
	direction = direction * (1.0F / n);
	float t   = 1e9F;
	if (direction.x > 1e-5F) t = std::fmin(t, (bounds.right - center.x) / direction.x);
	if (direction.x < -1e-5F) t = std::fmin(t, (bounds.left - center.x) / direction.x);
	if (direction.y > 1e-5F) t = std::fmin(t, (bounds.bottom - center.y) / direction.y);
	if (direction.y < -1e-5F) t = std::fmin(t, (bounds.top - center.y) / direction.y);
	point = center + direction * t;
	return true;
}

// One subtile is 2/3 of a yard, about 0.61 m.
inline auto SubtilesToMeters(float subtiles) -> int { return static_cast<int>(std::lround(subtiles * 0.61F)); }

}
