// Map Target: lock a place on the automap and show an on-screen indicator to it.
// Uses only public services of the D2RLoader Plugin SDK 0.6.0. It does not patch game memory.
#include "geometry.h"

#include <D2RLPlugin/context.h>
#include <D2RLPlugin/input.h>
#include <D2RLPlugin/overlay.h>
#include <D2RLPlugin/units.h>
#include <D2RLPlugin/version.h>
#include <D2RLPlugin/world.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

namespace Input   = D2RL::Input;
namespace Overlay = D2RL::Overlay;
namespace Units   = D2RL::Units;
namespace World   = D2RL::World;
using map_target::Bounds;
using map_target::Length;
using map_target::Vec;

// ---------- settings ----------
constexpr float    SnapRadius      = 16.0F; // automap px: snap to a waypoint or exit near the pointer
constexpr float    ArrivalRadius   = 6.0F;  // subtiles: the target counts as reached
constexpr float    AreaJump        = 60.0F; // subtiles: a longer move between areas was a warp, not a walk
constexpr float    NoticeSeconds   = 2.5F;
constexpr float    ArrowSize       = 60.0F; // px at 1080p; everything scales with the window height
constexpr float    TextSize        = 28.0F;
constexpr uint32_t WaypointOperate = 23;    // Objects.txt OperateFn "Waypoint Operate"

constexpr Overlay::Color Gold { 1.00F, 0.83F, 0.24F, 1.00F };
constexpr Overlay::Color Blue { 0.30F, 0.65F, 1.00F, 1.00F };
constexpr Overlay::Color Green { 0.29F, 0.87F, 0.50F, 1.00F };
constexpr Overlay::Color White { 1.00F, 1.00F, 1.00F, 1.00F };
constexpr Overlay::Color Shade { 0.00F, 0.00F, 0.00F, 0.85F };

enum class TargetKind { Point, Waypoint, Exit };

struct Target {
	bool       active = false;
	TargetKind kind   = TargetKind::Point;
	Vec        world;
	uint64_t   session = 0;
	// Areas reachable on foot from the target's area. World coordinates are not comparable elsewhere.
	uint32_t areas[32] {};
	uint32_t areaCount = 0;

	[[nodiscard]] auto Covers(uint32_t area) const -> bool { return std::find(areas, areas + areaCount, area) != areas + areaCount; }
	void Link(uint32_t area) {
		if (!Covers(area) && areaCount < std::size(areas)) areas[areaCount++] = area;
	}
};

const D2RL::OverlayService* g_overlay = nullptr;
const D2RL::UnitService*    g_units   = nullptr;
const D2RL::WorldService*   g_world   = nullptr;
const D2RL::InputService*   g_input   = nullptr;

// The SDK runs the action and the frame listener on the UI thread, so this state needs no lock.
Target   g_target;
uint32_t g_lastArea = 0;
Vec      g_lastPosition;
char     g_notice[96] {};
float    g_noticeLeft = 0;
float    g_clock      = 0;

void Notify(const char* text) {
	std::snprintf(g_notice, sizeof(g_notice), "%s", text);
	g_noticeLeft = NoticeSeconds;
}

auto KindName(TargetKind kind) -> const char* {
	switch (kind) {
		case TargetKind::Waypoint: return "Waypoint";
		case TargetKind::Exit:     return "Exit";
		case TargetKind::Point:    break;
	}
	return "Target";
}

auto KindColor(TargetKind kind) -> Overlay::Color {
	switch (kind) {
		case TargetKind::Waypoint: return Blue;
		case TargetKind::Exit:     return Green;
		case TargetKind::Point:    break;
	}
	return Gold;
}

// ---------- game state ----------
struct Player {
	Vec      world;
	uint32_t area    = 0;
	uint64_t session = 0;
};

auto ReadPlayer(const D2RL::PluginContext* context, Player& player) -> bool {
	Units::SessionInfo session { .structSize = Units::SessionInfoSize };
	if (g_units->getSessionInfo(context, &session) != Units::Result::Success) return false;
	D2RL::UnitHandle unit = D2RL::InvalidUnitHandle;
	if (g_units->getLocalPlayer(context, &unit) != Units::Result::Success || unit == D2RL::InvalidUnitHandle) return false;
	Units::UnitInfo info { .structSize = Units::UnitInfoSize };
	if (g_units->getUnitInfo(context, unit, &info) != Units::Result::Success || info.levelId == 0) return false;
	player.world   = { static_cast<float>(info.preciseX) / 65536.0F, static_cast<float>(info.preciseY) / 65536.0F };
	player.area    = info.levelId;
	player.session = session.generation;
	return true;
}

auto ToAutomap(const D2RL::PluginContext* context, Vec world, Vec& point, bool* visible = nullptr) -> bool {
	const Overlay::WorldPosition position { world.x, world.y };
	Overlay::Point               projected {};
	bool                         inside = false;
	if (g_overlay->worldToAutomap(context, &position, &projected, &inside) != Overlay::Result::Success) return false;
	point = { projected.x, projected.y };
	if (visible != nullptr) *visible = inside;
	return true;
}

auto ToScreen(const D2RL::PluginContext* context, Vec world, Vec& point, bool& visible) -> bool {
	const Overlay::WorldPosition position { world.x, world.y };
	Overlay::Point               projected {};
	if (g_overlay->worldToScreen(context, &position, &projected, &visible) != Overlay::Result::Success) return false;
	point = { projected.x, projected.y };
	return true;
}

// Tracks the areas where the target still makes sense.
void TrackAreas(const Player& player) {
	if (g_target.active && g_target.session != player.session) g_target = {};
	if (g_target.active && g_lastArea != 0 && g_lastArea != player.area) {
		const bool walked = Length(player.world - g_lastPosition) < AreaJump;
		if (walked && g_target.Covers(g_lastArea)) g_target.Link(player.area);
	}
	g_lastArea     = player.area;
	g_lastPosition = player.world;
}

// ---------- locking ----------
struct SnapSearch {
	Vec        pointer;
	float      best  = SnapRadius;
	bool       found = false;
	TargetKind kind  = TargetKind::Point;
	Vec        world;
};

auto __cdecl VisitSnapCandidate(const D2RL::PluginContext* context, const Units::UnitInfo* unit, void* userData) noexcept -> Units::Visit {
	auto&      search = *static_cast<SnapSearch*>(userData);
	TargetKind kind   = TargetKind::Exit;
	if (unit->identity.type == D2RL::Lifecycle::UnitType::Object) {
		if (g_world == nullptr) return Units::Visit::Continue;
		D2RL::UnitHandle  object = D2RL::InvalidUnitHandle;
		World::ObjectInfo info { .structSize = World::ObjectInfoSize };
		if (g_units->handleFromIdentity(context, &unit->identity, &object) != Units::Result::Success) return Units::Visit::Continue;
		if (g_world->getObjectInfo(context, object, &info) != World::Result::Success || info.operateFunction != WaypointOperate) return Units::Visit::Continue;
		kind = TargetKind::Waypoint;
	}
	const Vec world { static_cast<float>(unit->x), static_cast<float>(unit->y) };
	Vec       point;
	if (!ToAutomap(context, world, point)) return Units::Visit::Continue;
	const float distance = Length(point - search.pointer);
	if (distance < search.best) {
		search.best  = distance;
		search.found = true;
		search.kind  = kind;
		search.world = world;
	}
	return Units::Visit::Continue;
}

auto __cdecl OnLockAction(const D2RL::PluginContext* context, const Input::ActionEvent* event, void*) noexcept -> Input::ActionResult {
	if (!Input::HasActionEventField(event, Input::ActionEventRequiredSize) || event->kind != Input::ActionEventKind::Pressed) return Input::ActionResult::Ignored;
	Player player;
	if (!ReadPlayer(context, player)) return Input::ActionResult::Ignored;
	TrackAreas(player);

	Overlay::AutomapInfo automap { .structSize = Overlay::AutomapInfoSize };
	const bool           mapShown = g_overlay->getAutomapInfo(context, &automap) == Overlay::Result::Success && automap.shown != 0;
	Input::InputState    input { .structSize = Input::InputStateSize };
	if (g_input->getInputState(context, &input) != Input::Result::Success) return Input::ActionResult::Ignored;
	const Vec    pointer { static_cast<float>(input.pointerX), static_cast<float>(input.pointerY) };
	const Bounds mapBounds { automap.rectangle.left, automap.rectangle.top, automap.rectangle.right, automap.rectangle.bottom };

	// Outside the automap, the key clears the target.
	if (!mapShown || !mapBounds.Contains(pointer)) {
		if (!g_target.active) {
			Notify("Open the automap, point at a place and press the key");
			return Input::ActionResult::Ignored;
		}
		g_target = {};
		Notify("Target cleared");
		return Input::ActionResult::Handled;
	}

	// Pointing at the current target again also clears it.
	Vec current;
	if (g_target.active && g_target.Covers(player.area) && ToAutomap(context, g_target.world, current) && Length(current - pointer) < SnapRadius) {
		g_target = {};
		Notify("Target cleared");
		return Input::ActionResult::Handled;
	}

	constexpr float Step = 20.0F;
	Vec             origin, stepX, stepY, world;
	if (!ToAutomap(context, player.world, origin) || !ToAutomap(context, player.world + Vec { Step, 0 }, stepX) || !ToAutomap(context, player.world + Vec { 0, Step }, stepY)
	    || !map_target::AutomapToWorld(player.world, Step, origin, stepX, stepY, pointer, world)) {
		Notify("Could not read the automap here");
		return Input::ActionResult::Handled;
	}

	SnapSearch             search { .pointer = pointer };
	const Units::UnitQuery query {
		.structSize = Units::UnitQuerySize,
		.kindMask   = Units::KindObject | Units::KindTile,
		.classId    = D2RL::Lifecycle::InvalidUnitId,
		.owner      = D2RL::InvalidUnitHandle,
		.center     = D2RL::InvalidUnitHandle,
	};
	g_units->forEachUnit(context, &query, VisitSnapCandidate, &search, nullptr);

	g_target         = {};
	g_target.active  = true;
	g_target.kind    = search.found ? search.kind : TargetKind::Point;
	g_target.world   = search.found ? search.world : world;
	g_target.session = player.session;
	g_target.Link(player.area);
	char text[96];
	std::snprintf(text, sizeof(text), "%s locked", KindName(g_target.kind));
	Notify(text);
	return Input::ActionResult::Handled;
}

// ---------- drawing ----------
struct Painter {
	const D2RL::PluginContext* context;
	const Overlay::Frame*      frame;

	void Triangle(Vec a, Vec b, Vec c, Overlay::Color color) const {
		const Overlay::Vertex vertices[3] { { { a.x, a.y }, {}, color }, { { b.x, b.y }, {}, color }, { { c.x, c.y }, {}, color } };
		constexpr uint16_t    indices[3] { 0, 1, 2 };
		g_overlay->drawTriangles(context, frame->canvas, Overlay::InvalidImageHandle, vertices, 3, indices, 3);
	}
	// An arrowhead along `direction`, with a dark outline that keeps it readable on any background.
	void Arrow(Vec tip, Vec direction, float size, Overlay::Color color) const {
		const float n = Length(direction);
		if (n < 1e-4F) return;
		const Vec  d = direction * (1.0F / n), side { -d.y, d.x };
		const auto shape = [&](float margin, Overlay::Color fill) {
			const Vec p = tip + d * (margin * 1.6F), back = tip - d * (size + margin), notch = tip - d * (size * 0.68F + margin);
			const Vec a = back + side * (size * 0.62F + margin), b = back - side * (size * 0.62F + margin);
			Triangle(p, a, notch, fill);
			Triangle(p, notch, b, fill);
		};
		shape(size * 0.12F, Shade);
		shape(0, color);
	}
	void Ring(Vec center, float radius, float thickness, Overlay::Color color) const {
		const Overlay::Point c { center.x, center.y };
		g_overlay->drawCircle(context, frame->canvas, &c, radius, &Shade, thickness + 2.5F);
		g_overlay->drawCircle(context, frame->canvas, &c, radius, &color, thickness);
	}
	[[nodiscard]] auto Measure(const char* text, float size) const -> Vec {
		const Overlay::MeasureTextRequest request {
			.structSize = Overlay::MeasureTextRequestSize, .canvas = frame->canvas, .textSize = size, .text = text, .textLength = static_cast<uint32_t>(std::strlen(text))
		};
		Overlay::TextMetrics metrics { .structSize = Overlay::TextMetricsSize };
		if (g_overlay->measureText(context, &request, &metrics) != Overlay::Result::Success) return {};
		return { metrics.width, metrics.height };
	}
	void Text(Vec center, const char* text, Overlay::Color color, float size, const Bounds& limit) const {
		const Vec   box = Measure(text, size);
		const float x   = std::clamp(center.x - box.x * 0.5F, limit.left, std::max(limit.left, limit.right - box.x));
		const float y   = std::clamp(center.y - box.y * 0.5F, limit.top, std::max(limit.top, limit.bottom - box.y));
		const auto  put = [&](float offset, Overlay::Color fill) {
			const Overlay::TextRequest request {
				.structSize = Overlay::TextRequestSize,
				.canvas     = frame->canvas,
				.position   = { x + offset, y + offset },
				.color      = fill,
				.textSize   = size,
				.text       = text,
				.textLength = static_cast<uint32_t>(std::strlen(text)),
			};
			g_overlay->drawText(context, &request);
		};
		put(1.5F, Shade);
		put(0, color);
	}
};

auto DrawTarget(const Painter& painter, const Player& player, float width, float height, float unit, const Bounds& window) -> bool {
	const Vec   path     = g_target.world - player.world;
	const float distance = Length(path);
	char        text[96];
	if (distance <= ArrivalRadius) {
		std::snprintf(text, sizeof(text), "%s reached", KindName(g_target.kind));
		g_target = {};
		Notify(text);
		return false;
	}

	const auto  color = KindColor(g_target.kind);
	const float pulse = 0.5F + 0.5F * std::sin(g_clock * 4.0F);
	std::snprintf(text, sizeof(text), "%s  %d m", KindName(g_target.kind), map_target::SubtilesToMeters(distance));

	// The HUD covers the bottom of the picture, so that margin is larger.
	const Bounds free { width * 0.05F, height * 0.08F, width * 0.95F, height * 0.80F };
	Vec          self, point, ahead;
	bool         selfVisible = false, visible = false, unused = false, drawn = false;
	if (ToScreen(painter.context, g_target.world, point, visible) && visible && free.Contains(point)) {
		painter.Ring(point, (26 + 6 * pulse) * unit, 3.5F * unit, color);
		const Vec tip = point - Vec { 0, (42 + 10 * pulse) * unit };
		painter.Arrow(tip, { 0, 1 }, 44 * unit, color);
		painter.Text(tip - Vec { 0, 70 * unit }, text, White, TextSize * unit, window);
		drawn = true;
	} else if (ToScreen(painter.context, player.world, self, selfVisible) && ToScreen(painter.context, player.world + path * (std::min(distance, 8.0F) / distance), ahead, unused)) {
		// Projection can fail far from the camera, so the direction comes from a point near the player.
		Vec edge;
		if (map_target::PointOnEdge(free, self, ahead - self, edge)) {
			const Vec direction = (ahead - self) * (1.0F / std::max(Length(ahead - self), 1e-4F));
			painter.Arrow(edge + direction * (6 * pulse * unit), direction, ArrowSize * unit, color);
			// The offset covers the whole label box along the arrow, so they never overlap.
			const Vec   box  = painter.Measure(text, TextSize * unit);
			const float half = (std::fabs(direction.x) * box.x + std::fabs(direction.y) * box.y) * 0.5F;
			painter.Text(edge - direction * (ArrowSize * 1.3F * unit + half), text, White, TextSize * unit, window);
			drawn = true;
		}
	}

	Vec  onMap;
	bool inside = false;
	if (ToAutomap(painter.context, g_target.world, onMap, &inside) && inside) {
		painter.Ring(onMap, (9 + 3 * pulse) * unit, 2.5F * unit, color);
		drawn = true;
	}
	return drawn;
}

auto __cdecl OnFrame(const D2RL::PluginContext* context, const Overlay::Frame* frame, void*) noexcept -> Overlay::FrameResult {
	g_clock       = std::fmod(g_clock + frame->deltaTimeSeconds, 1000.0F);
	g_noticeLeft -= frame->deltaTimeSeconds;

	Player player;
	if (!ReadPlayer(context, player)) return Overlay::FrameResult::Nothing;
	TrackAreas(player);

	const Painter painter { context, frame };
	const float   width = frame->screenWidth, height = frame->screenHeight, unit = height / 1080.0F;
	const Bounds  window { 8 * unit, 8 * unit, width - 8 * unit, height - 8 * unit };
	bool          drawn = g_target.active && g_target.Covers(player.area) && DrawTarget(painter, player, width, height, unit, window);
	if (g_noticeLeft > 0) {
		painter.Text({ width * 0.5F, height * 0.16F }, g_notice, White, TextSize * unit, window);
		drawn = true;
	}
	return drawn ? Overlay::FrameResult::Drawn : Overlay::FrameResult::Nothing;
}

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = "map-target",
	.name        = "Map Target",
	.version     = "0.1.0",
	.author      = "mod-d2r",
	.description = "Locks a place on the automap and shows an on-screen indicator to it.",
	.flags       = D2RL::PluginFlags::Client,
};

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* { return &Info; }

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (!D2RL::HasContext(context)) return false;
	const bool services = context->QueryService(&g_overlay) == D2RL::ServiceQueryResult::Success && context->QueryService(&g_units) == D2RL::ServiceQueryResult::Success
	                      && context->QueryService(&g_input) == D2RL::ServiceQueryResult::Success;
	// worldToAutomap and getInputState arrived in SDK 0.6.0, with D2RLoader 1.4.2.
	if (!services || !D2RL::HasOverlayServiceField(g_overlay, D2RL::OverlayServiceWorldToAutomapFieldEnd) || g_overlay->worldToAutomap == nullptr
	    || !D2RL::HasInputServiceField(g_input, offsetof(D2RL::InputService, getInputState) + sizeof(void*)) || g_input->getInputState == nullptr
	    || !D2RL::HasUnitServiceField(g_units, D2RL::UnitServiceRequiredSize)) {
		context->LogError("Map Target needs D2RLoader 1.4.2 or newer.");
		return false;
	}
	// Without the world service the plugin still works, but it cannot recognize waypoints.
	if (context->QueryService(&g_world) != D2RL::ServiceQueryResult::Success || !D2RL::HasWorldServiceField(g_world, offsetof(D2RL::WorldService, getObjectInfo) + sizeof(void*))) g_world = nullptr;

	const Input::ActionRegistration action {
		.structSize       = Input::ActionRegistrationSize,
		.logicalId        = "lock-target",
		.displayName      = "Lock map target",
		.category         = "Map Target",
		.defaultPrimary   = { .key = Input::Key::MiddleMouse },
		.defaultSecondary = { .key = Input::Key::F9 },
		.callback         = OnLockAction,
	};
	Input::ActionHandle actionHandle = Input::InvalidHandle;
	if (g_input->registerAction(context, &action, &actionHandle) != Input::Result::Success) return false;

	const Overlay::FrameListenerRegistration listener {
		.structSize = Overlay::FrameListenerRegistrationSize,
		.phase      = Overlay::Phase::AfterGameUi,
		.callback   = OnFrame,
	};
	Overlay::ListenerHandle listenerHandle = Overlay::InvalidListenerHandle;
	if (g_overlay->registerFrameListener(context, &listener, &listenerHandle) != Overlay::Result::Success) return false;
	context->LogInfo("Map Target loaded.");
	return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { g_target = {}; }
