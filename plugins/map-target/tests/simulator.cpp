// Simulates D2RLoader: implements the services the plugin uses, drives it the way
// the game would, and checks the result. It also records the drawing as text, which
// render_scenes.py turns into images.
#include "../src/map_target.cpp"

#include <fstream>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using D2RL::PluginContext;
using UnitType = D2RL::Lifecycle::UnitType;
constexpr float Width = 1920, Height = 1080;
constexpr float ScreenScale = 28.8F, MapScale = 2.9F;
constexpr Bounds FreeArea { Width * 0.05F, Height * 0.08F, Width * 0.95F, Height * 0.80F };

struct FakeUnit {
	UnitType type;
	uint32_t id, operateFunction;
	Vec      world;
};

struct FakeGame {
	Vec                            player { 5000, 5000 };
	uint32_t                       area     = 2;
	uint64_t                       session  = 1;
	bool                           mapShown = true;
	Vec                            pointer;
	std::vector<FakeUnit>          units;
	std::string                    error;
	std::ostringstream*            recorder = nullptr;
	Vec                            firstRing, arrowTip;
	std::vector<Vec>               arrowSamples;
	Bounds                         label;
	std::vector<std::string>       texts;
	int                            rings = 0, triangles = 0, invalid = 0;
	Input::ActionCallback          onAction = nullptr;
	Overlay::FrameListenerCallback onFrame  = nullptr;
} game;

auto Isometric(Vec d, float scale) -> Vec { return { (d.x - d.y) * scale, (d.x + d.y) * scale * 0.5F }; }
auto OnScreen(Vec world) -> Vec { return Vec { Width / 2, Height * 0.46F } + Isometric(world - game.player, ScreenScale); }
auto OnMap(Vec world) -> Vec { return Vec { Width / 2, Height / 2 } + Isometric(world - game.player, MapScale); }
auto InWindow(Vec p) -> bool { return p.x >= 0 && p.x <= Width && p.y >= 0 && p.y <= Height; }

void CheckFinite(std::initializer_list<float> values) {
	for (float v : values) game.invalid += !std::isfinite(v);
}
void RecordColor(const Overlay::Color& c) {
	for (float v : { c.red, c.green, c.blue, c.alpha }) game.invalid += !(v >= 0 && v <= 1);
	if (game.recorder) *game.recorder << ' ' << c.red << ' ' << c.green << ' ' << c.blue << ' ' << c.alpha;
}

// --- overlay service ---
auto WorldToScreen(const PluginContext*, const Overlay::WorldPosition* p, Overlay::Point* out, bool* visible) noexcept -> Overlay::Result {
	const Vec world { p->x, p->y };
	*out     = {};
	*visible = false;
	if (Length(world - game.player) > 150) return Overlay::Result::Unavailable; // imitates a failed projection far away
	const Vec point = OnScreen(world);
	*out            = { point.x, point.y };
	*visible        = InWindow(point);
	return Overlay::Result::Success;
}
auto WorldToAutomap(const PluginContext*, const Overlay::WorldPosition* p, Overlay::Point* out, bool* visible) noexcept -> Overlay::Result {
	*out     = {};
	*visible = false;
	if (!game.mapShown) return Overlay::Result::Success;
	const Vec point = OnMap({ p->x, p->y });
	*out            = { point.x, point.y };
	*visible        = InWindow(point);
	return Overlay::Result::Success;
}
auto GetAutomapInfo(const PluginContext*, Overlay::AutomapInfo* info) noexcept -> Overlay::Result {
	info->shown     = game.mapShown;
	info->rectangle = game.mapShown ? Overlay::Rect { 0, 0, Width, Height } : Overlay::Rect {};
	return Overlay::Result::Success;
}
auto DrawTriangles(const PluginContext*, Overlay::CanvasHandle, Overlay::ImageHandle, const Overlay::Vertex* v, uint32_t count, const uint16_t* indices, uint32_t indexCount) noexcept
    -> Overlay::Result {
	for (uint32_t k = 0; k < indexCount; ++k) game.invalid += indices[k] >= count;
	++game.triangles;
	if (game.recorder) *game.recorder << "T";
	for (uint32_t k = 0; k < 3; ++k) {
		CheckFinite({ v[k].position.x, v[k].position.y });
		if (game.recorder) *game.recorder << ' ' << v[k].position.x << ' ' << v[k].position.y;
	}
	RecordColor(v[0].color);
	if (game.recorder) *game.recorder << '\n';
	const Vec a { v[0].position.x, v[0].position.y }, b { v[1].position.x, v[1].position.y }, c { v[2].position.x, v[2].position.y };
	game.arrowTip = a;
	for (int i = 0; i <= 8; ++i)
		for (int j = 0; i + j <= 8; ++j) game.arrowSamples.push_back(a * (static_cast<float>(i) / 8) + b * (static_cast<float>(j) / 8) + c * (static_cast<float>(8 - i - j) / 8));
	return Overlay::Result::Success;
}
auto DrawCircle(const PluginContext*, Overlay::CanvasHandle, const Overlay::Point* center, float radius, const Overlay::Color* color, float thickness) noexcept -> Overlay::Result {
	CheckFinite({ center->x, center->y, radius, thickness });
	game.invalid += radius <= 0 || thickness <= 0;
	if (game.rings++ == 0) game.firstRing = { center->x, center->y };
	if (game.recorder) *game.recorder << "C " << center->x << ' ' << center->y << ' ' << radius << ' ' << thickness;
	RecordColor(*color);
	if (game.recorder) *game.recorder << '\n';
	return Overlay::Result::Success;
}
auto TextBox(float size, uint32_t length) -> Vec { return { size * 0.52F * static_cast<float>(length), size * 1.2F }; }
auto MeasureText(const PluginContext*, const Overlay::MeasureTextRequest* request, Overlay::TextMetrics* metrics) noexcept -> Overlay::Result {
	const Vec box   = TextBox(request->textSize, request->textLength);
	metrics->width  = box.x;
	metrics->height = box.y;
	return Overlay::Result::Success;
}
auto DrawText(const PluginContext*, const Overlay::TextRequest* request) noexcept -> Overlay::Result {
	CheckFinite({ request->position.x, request->position.y });
	game.texts.emplace_back(request->text, request->textLength);
	const Vec box = TextBox(request->textSize, request->textLength);
	game.label    = { request->position.x, request->position.y, request->position.x + box.x, request->position.y + box.y };
	if (game.recorder) *game.recorder << "X " << request->position.x << ' ' << request->position.y << ' ' << request->textSize;
	RecordColor(request->color);
	if (game.recorder) *game.recorder << ' ' << game.texts.back() << '\n';
	return Overlay::Result::Success;
}
auto RegisterFrameListener(const PluginContext*, const Overlay::FrameListenerRegistration* r, Overlay::ListenerHandle* handle) noexcept -> Overlay::Result {
	if (r->structSize < Overlay::FrameListenerRegistrationRequiredSize || r->flags || r->reserved) return Overlay::Result::InvalidArgument;
	game.onFrame = r->callback;
	*handle      = 1;
	return Overlay::Result::Success;
}

// --- unit, world and input services ---
auto GetLocalPlayer(const PluginContext*, D2RL::UnitHandle* handle) noexcept -> Units::Result {
	*handle = static_cast<D2RL::UnitHandle>(1);
	return Units::Result::Success;
}
auto GetUnitInfo(const PluginContext*, D2RL::UnitHandle, Units::UnitInfo* info) noexcept -> Units::Result {
	info->preciseX = static_cast<uint32_t>(game.player.x * 65536.0F);
	info->preciseY = static_cast<uint32_t>(game.player.y * 65536.0F);
	info->levelId  = game.area;
	return Units::Result::Success;
}
auto GetSessionInfo(const PluginContext*, Units::SessionInfo* info) noexcept -> Units::Result {
	info->generation = game.session;
	return game.session ? Units::Result::Success : Units::Result::Unavailable;
}
auto HandleFromIdentity(const PluginContext*, const D2RL::Lifecycle::UnitIdentity* identity, D2RL::UnitHandle* handle) noexcept -> Units::Result {
	*handle = static_cast<D2RL::UnitHandle>(identity->id);
	return Units::Result::Success;
}
auto ForEachUnit(const PluginContext* context, const Units::UnitQuery* query, Units::UnitCallback callback, void* userData, uint32_t*) noexcept -> Units::Result {
	if (query->structSize < Units::UnitQueryRequiredSize) return Units::Result::InvalidArgument;
	for (const auto& unit : game.units) {
		if (query->kindMask && !(query->kindMask & (1U << static_cast<uint32_t>(unit.type)))) continue;
		Units::UnitInfo info { .structSize = Units::UnitInfoSize };
		info.identity = Units::Identity(unit.type, unit.id);
		info.x        = static_cast<uint32_t>(unit.world.x);
		info.y        = static_cast<uint32_t>(unit.world.y);
		if (callback(context, &info, userData) == Units::Visit::Stop) break;
	}
	return Units::Result::Success;
}
auto GetObjectInfo(const PluginContext*, D2RL::UnitHandle handle, World::ObjectInfo* info) noexcept -> World::Result {
	for (const auto& unit : game.units) {
		if (static_cast<D2RL::UnitHandle>(unit.id) != handle) continue;
		info->operateFunction = unit.operateFunction;
		return World::Result::Success;
	}
	return World::Result::NotFound;
}
auto GetInputState(const PluginContext*, Input::InputState* state) noexcept -> Input::Result {
	state->pointerX = static_cast<int32_t>(std::lround(game.pointer.x));
	state->pointerY = static_cast<int32_t>(std::lround(game.pointer.y));
	return Input::Result::Success;
}
auto RegisterAction(const PluginContext*, const Input::ActionRegistration* r, Input::ActionHandle* handle) noexcept -> Input::Result {
	game.onAction = r->callback;
	*handle       = 1;
	return Input::Result::Success;
}

D2RL::OverlayService overlayService {};
D2RL::UnitService    unitService {};
D2RL::WorldService   worldService {};
D2RL::InputService   inputService {};
D2RL::PluginApi      api {};
PluginContext        context {};

auto QueryService(const PluginContext*, D2RL::ServiceId id, uint32_t, const void** service) noexcept -> D2RL::ServiceQueryResult {
	switch (id) {
		case D2RL::ServiceId::Overlay: *service = &overlayService; break;
		case D2RL::ServiceId::Unit:    *service = &unitService; break;
		case D2RL::ServiceId::World:   *service = &worldService; break;
		case D2RL::ServiceId::Input:   *service = &inputService; break;
		default:                       return D2RL::ServiceQueryResult::UnknownService;
	}
	return D2RL::ServiceQueryResult::Success;
}
void LogError(const PluginContext*, const char* message) noexcept { game.error = message; }
void LogInfo(const PluginContext*, const char*) noexcept {}

void SetUpServices() {
	overlayService                       = { .serviceSize = D2RL::OverlayServiceSize, .serviceVersion = D2RL::OverlayService::AbiVersion };
	overlayService.worldToScreen         = WorldToScreen;
	overlayService.worldToAutomap        = WorldToAutomap;
	overlayService.getAutomapInfo        = GetAutomapInfo;
	overlayService.drawTriangles         = DrawTriangles;
	overlayService.drawCircle            = DrawCircle;
	overlayService.measureText           = MeasureText;
	overlayService.drawText              = DrawText;
	overlayService.registerFrameListener = RegisterFrameListener;
	unitService                          = { .serviceSize = sizeof(unitService), .serviceVersion = D2RL::UnitService::AbiVersion };
	unitService.getLocalPlayer           = GetLocalPlayer;
	unitService.getUnitInfo              = GetUnitInfo;
	unitService.getSessionInfo           = GetSessionInfo;
	unitService.handleFromIdentity       = HandleFromIdentity;
	unitService.forEachUnit              = ForEachUnit;
	worldService                         = { .serviceSize = sizeof(worldService), .serviceVersion = D2RL::WorldService::AbiVersion };
	worldService.getObjectInfo           = GetObjectInfo;
	inputService                         = { .serviceSize = sizeof(inputService), .serviceVersion = D2RL::InputService::AbiVersion };
	inputService.registerAction          = RegisterAction;
	inputService.getInputState           = GetInputState;
	api.apiSize                          = D2RL::PluginApiFullSize;
	api.queryService                     = QueryService;
	api.logError                         = LogError;
	api.logInfo                          = LogInfo;
	context.contextSize                  = D2RL::PluginContextSize;
	context.abiVersion                   = D2RL_PLUGIN_ABI_VERSION;
	context.api                          = &api;
}

// --- test helpers ---
int  failures = 0;
void Expect(bool passed, const char* name) {
	std::cout << (passed ? "ok    " : "FAIL  ") << name << '\n';
	failures += !passed;
}
auto Press(Vec pointer) -> Input::ActionResult {
	game.pointer = pointer;
	const Input::ActionEvent event { .structSize = Input::ActionEventSize, .kind = Input::ActionEventKind::Pressed };
	return game.onAction(&context, &event, nullptr);
}
auto RunFrame(float seconds = 0.016F, std::ostringstream* recorder = nullptr) -> Overlay::FrameResult {
	game.rings = game.triangles = 0;
	game.texts.clear();
	game.arrowSamples.clear();
	game.recorder = recorder;
	const Overlay::Frame frame { .structSize = Overlay::FrameSize, .canvas = 1, .screenWidth = Width, .screenHeight = Height, .deltaTimeSeconds = seconds, .defaultTextSize = 24 };
	const auto           result = game.onFrame(&context, &frame, nullptr);
	game.recorder               = nullptr;
	return result;
}
void RecordScene(const char* path) {
	std::ostringstream drawing;
	RunFrame(3.0F); // let the notice expire
	RunFrame(0.35F, &drawing);
	std::ofstream(path) << "P " << game.player.x << ' ' << game.player.y << ' ' << game.mapShown << '\n' << drawing.str();
}
auto Near(Vec a, Vec b, float tolerance) -> bool { return Length(a - b) <= tolerance; }
auto SameDirection(Vec a, Vec b) -> bool { return (a.x * b.x + a.y * b.y) / (Length(a) * Length(b)) > 0.999F; }
auto OnFreeAreaEdge(Vec p) -> bool {
	const float gap = std::min({ std::fabs(p.x - FreeArea.left), std::fabs(p.x - FreeArea.right), std::fabs(p.y - FreeArea.top), std::fabs(p.y - FreeArea.bottom) });
	return gap < 8 && InWindow(p) && p.y < Height * 0.82F;
}

void TestLoading() {
	overlayService.serviceSize = D2RL::OverlayServiceGetViewInfoFieldEnd;
	Expect(!D2RLoaderLoadPlugin(&context) && !game.error.empty(), "old loader: refuses to load and logs why");
	overlayService.serviceSize = D2RL::OverlayServiceSize;
	Expect(D2RLoaderLoadPlugin(&context) && game.onAction && game.onFrame, "loads and registers the action and the frame listener");
}

void TestLocking(Vec openPlace) {
	const Vec waypoint = game.units[0].world, chest = game.units[1].world, exit = game.units[2].world;
	game.mapShown = false;
	Expect(Press({ 900, 500 }) == Input::ActionResult::Ignored && !g_target.active, "automap closed: locks nothing");
	game.mapShown = true;
	Expect(Press(OnMap(openPlace)) == Input::ActionResult::Handled && g_target.kind == TargetKind::Point && Near(g_target.world, openPlace, 0.5F), "locks any automap point at the right position");
	Press(OnMap(waypoint) + Vec { 9, -5 });
	Expect(g_target.kind == TargetKind::Waypoint && Near(g_target.world, waypoint, 0.01F), "snaps to a waypoint near the pointer");
	RecordScene("build/scene_waypoint.txt");
	Press(OnMap(exit) + Vec { -4, 6 });
	Expect(g_target.kind == TargetKind::Exit, "snaps to an exit near the pointer");
	Press(OnMap(chest));
	Expect(g_target.kind == TargetKind::Point, "does not mistake a chest for a waypoint");
	Expect(Press(OnMap(chest) + Vec { 3, 3 }) == Input::ActionResult::Handled && !g_target.active, "pointing at the target again clears it");
	Press(OnMap(openPlace));
	game.mapShown = false;
	Expect(Press({ 100, 100 }) == Input::ActionResult::Handled && !g_target.active, "with the automap closed, the key clears the target");
	game.mapShown = true;
}

void TestArrow(Vec openPlace) {
	Press(OnMap(openPlace));
	RunFrame(3.0F);
	const Vec self       = OnScreen(game.player);
	bool      directions = true, edges = true, labels = true;
	for (int degrees = 0; degrees < 360; degrees += 5) {
		const float radians = static_cast<float>(degrees) * 0.0174533F;
		g_target.world      = game.player + Vec { std::cos(radians), std::sin(radians) } * 120.0F;
		RunFrame();
		directions = directions && game.triangles == 4 && SameDirection(Isometric(g_target.world - game.player, 1), game.arrowTip - self);
		edges      = edges && OnFreeAreaEdge(game.arrowTip);
		labels     = labels && InWindow({ game.label.left, game.label.top }) && InWindow({ game.label.right, game.label.bottom });
		for (Vec sample : game.arrowSamples) labels = labels && !game.label.Contains(sample);
	}
	Expect(directions, "off screen: the arrow points the right way in 72 directions");
	Expect(edges, "off screen: the arrow stays on the edge and off the HUD in 72 directions");
	Expect(labels, "off screen: the label never covers the arrow or leaves the window");
	g_target = {};
	Press(OnMap({ 4760, 5010 }));
	RunFrame();
	Expect(g_target.active && game.triangles == 4 && game.arrowTip.x < Width * 0.1F, "far away: the arrow works without a projection");
}

void TestTravel(Vec openPlace) {
	Press(OnMap(openPlace));
	game.player = { 5040, 5010 };
	RunFrame();
	game.area   = 3;
	game.player = { 5042, 5010 };
	RunFrame();
	Expect(game.triangles > 0, "walking into the next area keeps the indicator");
	game.area   = 9;
	game.player = { 12000, 900 };
	RunFrame(3.0F);
	RunFrame();
	Expect(g_target.active && game.triangles == 0 && game.rings == 0, "entering a cave hides the indicator");
	game.area   = 3;
	game.player = { 5042, 5010 };
	RunFrame();
	Expect(game.triangles > 0, "leaving the cave shows the indicator again");

	game.player = { 5092, 5018 };
	RunFrame();
	Expect(game.triangles == 4 && Near(game.firstRing, OnScreen(g_target.world), 1.0F), "on screen: the ring sits on the target");
	game.mapShown = false;
	RecordScene("build/scene_visible.txt");
	game.mapShown = true;
	game.player   = { 5098, 5023 };
	RunFrame();
	Expect(!g_target.active && !game.texts.empty() && game.texts.back().find("reached") != std::string::npos, "arriving clears the target and says so");
}

void TestSessions() {
	Press(OnMap({ 5150, 5023 }));
	game.session = 2;
	RunFrame();
	Expect(!g_target.active, "a new game clears the old target");
	game.session = 0;
	Expect(RunFrame() == Overlay::FrameResult::Nothing && Press({ 5, 5 }) == Input::ActionResult::Ignored, "outside a game: does nothing");
	Expect(game.invalid == 0, "no drawing call had an invalid value");
}

}

int main() {
	std::cout << std::unitbuf;
	SetUpServices();
	TestLoading();
	if (!game.onAction || !game.onFrame) return 1;
	game.units = { { UnitType::Object, 10, WaypointOperate, { 5060, 4970 } }, { UnitType::Object, 11, 4, { 5030, 5040 } }, { UnitType::Tile, 12, 0, { 4900, 5080 } } };
	const Vec openPlace { 5100, 5025 };
	TestLocking(openPlace);
	TestArrow(openPlace);
	g_target = {};
	TestTravel(openPlace);
	TestSessions();
	D2RLoaderUnloadPlugin();
	std::cout << (failures ? "\nSome tests failed.\n" : "\nAll tests passed.\n");
	return failures != 0;
}
