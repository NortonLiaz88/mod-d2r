#pragma once
// Draws the arrow, the name of the target, and the line on the automap.
#include "targets.h"

#include <cmath>

namespace target_finder {

struct Point {
	int x, y;
};

// The world in pixels, before the camera moves it. x and y are in subtiles.
inline auto WorldToPixels(int x, int y) -> Point { return { (x - y) * 16, (x + y) * 8 }; }

inline auto PixelsToWorld(int x, int y) -> Point { return { (x / 16 + y / 8) / 2, (y / 8 - x / 16) / 2 }; }

inline auto DistanceInMeters(Point from, Point to) -> int {
	return static_cast<int>(std::lround(std::hypot(to.x - from.x, to.y - from.y) * 0.61));
}

// Cuts the line to the part inside the area. Returns false when nothing is left.
inline auto ClipLine(Point& from, Point& to, const RECT& area) -> bool {
	const double dx = to.x - from.x, dy = to.y - from.y;
	double       start = 0, end = 1;
	const auto   cut = [&](double direction, double room) {
		if (direction == 0) return room >= 0;
		const double at = room / direction;
		if (direction < 0) start = std::max(start, at);
		else end = std::min(end, at);
		return start <= end;
	};
	if (!cut(-dx, from.x - area.left) || !cut(dx, area.right - from.x) || !cut(-dy, from.y - area.top) || !cut(dy, area.bottom - from.y))
		return false;
	const Point origin = from;
	from = { static_cast<int>(std::lround(origin.x + dx * start)), static_cast<int>(std::lround(origin.y + dy * start)) };
	to   = { static_cast<int>(std::lround(origin.x + dx * end)), static_cast<int>(std::lround(origin.y + dy * end)) };
	return true;
}

constexpr int COLOR_BY_KIND[] = { 155, 111, 153, 101, 129, 32 };  // palette colors that are the same in every act
constexpr int OUTLINE         = 172;
constexpr int FONT            = 6;
constexpr int TEXT_WHITE      = 0;
constexpr int LINE_HEIGHT     = 14;
constexpr int RADIUS_X = 120, RADIUS_Y = 75;  // the arrow moves on this ellipse around the character
constexpr int CHARACTER_HEIGHT = 40;          // half of the character, so that the ellipse is around its middle

class Painter {
public:
	Painter(const d2::DrawApi& draw) : m_draw(draw), m_screen { 0, 0, *draw.screenWidth - 1, *draw.screenHeight - 48 } {}

	void Line(Point from, Point to, int color) const {
		if (ClipLine(from, to, m_screen)) m_draw.line(from.x, from.y, to.x, to.y, color, 0xFF);
	}

	// A filled arrow head. The direction is (x, y), with length 1.
	void Arrow(Point tip, double x, double y, int color) const {
		constexpr int LENGTH = 32, HALF_WIDTH = 13, NOTCH = 8;
		const auto    at = [&](double back, double side) {
			return Point { static_cast<int>(std::lround(tip.x - x * back - y * side)), static_cast<int>(std::lround(tip.y - y * back + x * side)) };
		};
		const Point front = at(-3, 0), left = at(LENGTH + 2, HALF_WIDTH + 2), right = at(LENGTH + 2, -HALF_WIDTH - 2), middle = at(LENGTH - NOTCH + 2, 0);
		for (int i = 0; i <= 2 * HALF_WIDTH; ++i) {
			const double side = HALF_WIDTH - i * 0.5;
			const double back = LENGTH - NOTCH + NOTCH * side / HALF_WIDTH;
			Line(tip, at(back, side), color);
			Line(tip, at(back, -side), color);
		}
		Line(front, left, OUTLINE);
		Line(left, middle, OUTLINE);
		Line(middle, right, OUTLINE);
		Line(right, front, OUTLINE);
	}

	// Centered on x, and moved to stay on the screen.
	void Label(const wchar_t* text, Point position) const {
		const int font  = m_draw.setFont(FONT);
		const int width = m_draw.textWidth(text);
		const int x     = std::clamp<int>(position.x - width / 2, 4, std::max<int>(4, m_screen.right - width - 4));
		const int y     = std::clamp<int>(position.y, 20, m_screen.bottom - 4);
		m_draw.text(text, x, y, TEXT_WHITE, 0);
		m_draw.setFont(font);
	}

private:
	const d2::DrawApi& m_draw;
	RECT               m_screen;
};

// The point of the world under a point of the automap, in subtiles.
inline auto AutomapToWorld(const d2::DrawApi& draw, Point screen) -> Point {
	return PixelsToWorld((screen.x - 8 + *draw.automapX) * *draw.automapScale, (screen.y + 8 + *draw.automapY) * *draw.automapScale);
}

inline void DrawOnAutomap(const d2::DrawApi& draw, Point player, Point target, int color) {
	if (*draw.automapOn == 0 || *draw.automapScale <= 0) return;
	const auto place = [&](Point pixels) {
		return Point { pixels.x / *draw.automapScale - *draw.automapX + 8, pixels.y / *draw.automapScale - *draw.automapY - 8 };
	};
	RECT area   = *draw.automapArea;
	area.left   = std::max(area.left, 0L);
	area.top    = std::max(area.top, 0L);
	area.right  = std::min(area.right, static_cast<LONG>(*draw.screenWidth - 1));
	area.bottom = std::min(area.bottom, static_cast<LONG>(*draw.screenHeight - 1));
	const Point end  = place(target);
	Point       from = place(player), to = end;
	if (ClipLine(from, to, area)) draw.line(from.x, from.y, to.x, to.y, color, 0xFF);
	if (end.x - 4 < area.left || end.x + 4 > area.right || end.y - 4 < area.top || end.y + 4 > area.bottom) return;
	draw.line(end.x - 4, end.y, end.x, end.y - 4, color, 0xFF);
	draw.line(end.x, end.y - 4, end.x + 4, end.y, color, 0xFF);
	draw.line(end.x + 4, end.y, end.x, end.y + 4, color, 0xFF);
	draw.line(end.x, end.y + 4, end.x - 4, end.y, color, 0xFF);
}

// The destination is the area at the end of the route, or null.
inline void DrawTarget(const d2::DrawApi& draw, d2::Unit* player, const Target& target, const wchar_t* destination = nullptr) {
	const Point   from  = { draw.unitX(player), draw.unitY(player) };
	const Point   to    = WorldToPixels(target.x, target.y);
	const int     color = COLOR_BY_KIND[target.kind];
	const Painter painter(draw);
	DrawOnAutomap(draw, from, to, color);

	wchar_t label[80];
	swprintf(label, std::size(label), L"%ls  %d m", target.name, DistanceInMeters(PixelsToWorld(from.x, from.y), { target.x, target.y }));
	const auto drawLabels = [&](Point position, bool above) {
		if (!destination) return painter.Label(label, position);
		wchar_t route[80];
		swprintf(route, std::size(route), L"to %ls", destination);
		if (above) position.y -= LINE_HEIGHT;
		painter.Label(label, position);
		painter.Label(route, { position.x, position.y + LINE_HEIGHT });
	};
	const Point  camera = { draw.cameraX(), draw.cameraY() };
	const double dx = to.x - from.x, dy = to.y - from.y;
	const double reach = std::hypot(dx / RADIUS_X, dy / RADIUS_Y);  // 1 on the ellipse
	if (reach <= 1.3) {
		// The target is close: point down at it.
		const Point tip = { to.x - camera.x, to.y - camera.y - 30 };
		painter.Arrow(tip, 0, 1, color);
		drawLabels({ tip.x, tip.y - 38 }, true);
		return;
	}
	const Point center = { from.x - camera.x, from.y - camera.y - CHARACTER_HEIGHT };
	const Point tip    = { center.x + static_cast<int>(std::lround(dx / reach)), center.y + static_cast<int>(std::lround(dy / reach)) };
	const double length = std::hypot(dx, dy);
	painter.Arrow(tip, dx / length, dy / length, color);
	drawLabels({ tip.x, dy < 0 ? tip.y - 10 : tip.y + 24 }, dy < 0);
}

}
