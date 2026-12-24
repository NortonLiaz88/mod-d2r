// Tests the hats and the candy cane weapons. With a file name as argument, it also saves a drawing.
#include "../src/hats.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace d2;
using namespace target_finder;

static int g_failures = 0;
#define CHECK(condition) \
	if (!(condition)) printf("line %d failed: %s\n", __LINE__, #condition), ++g_failures

static int     g_width = 640, g_height = 480, g_lines = 0;
static uint8_t g_image[480][640];
static void __stdcall DrawLine(int x1, int y1, int x2, int y2, int color, int) {
	++g_lines;
	CHECK(y1 == y2 && x1 < x2 && x1 >= 0 && x2 < g_width && y1 >= 0 && y1 < g_height - PANEL_HEIGHT);
	for (int x = x1; x < x2; ++x) g_image[y1][x] = static_cast<uint8_t>(color);
}

// Packs a drawing like the game does, from the last row up.
static auto Pack(const std::vector<std::string>& rows, int x, int y) -> std::vector<uint8_t> {
	std::vector<uint8_t> out(offsetof(Picture, data));
	auto&                header = *reinterpret_cast<Picture*>(out.data());
	header.width = static_cast<int>(rows[0].size()), header.height = static_cast<int>(rows.size()), header.x = x, header.y = y;
	for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
		for (size_t at = 0; at < row->size();) {
			size_t end = at;
			while (end < row->size() && ((*row)[end] == ' ') == ((*row)[at] == ' ')) ++end;
			const bool empty = (*row)[at] == ' ';
			if (!(empty && end == row->size())) {  // the empty end of a row is left out
				out.push_back(static_cast<uint8_t>((end - at) | (empty ? 0x80 : 0)));
				if (!empty) out.insert(out.end(), end - at, 200);
			}
			at = end;
		}
		out.push_back(0x80);
	}
	return out;
}

static auto AsPicture(std::vector<uint8_t>& bytes) -> Picture* { return reinterpret_cast<Picture*>(bytes.data()); }

static void TestPlaces() {
	CHECK(GetHatPlace(0) == HatPlace::Head && GetHatPlace(19) == HatPlace::Body && GetHatPlace(141) == HatPlace::Body && GetHatPlace(522) == HatPlace::Head);
	CHECK(GetHatPlace(63) == HatPlace::None && GetHatPlace(149) == HatPlace::None && GetHatPlace(5000) == HatPlace::None);  // a quill rat, a chicken

	// A helmet with a thin horn.
	auto       helmet = Pack({ "  #       ", "  #       ", "  ######  ", " ######## ", " ######## ", " ######## ", "  ######  " }, -5, -60);
	const auto head   = FindHead(*AsPicture(helmet), HatPlace::Head);
	CHECK(head && head->top == -64 && head->middle == 0 && head->width == 8);

	// A body with a raised arm at the side, 24 pixels from the middle.
	std::vector<std::string> rows(40, std::string(60, ' '));
	for (int y = 0; y < 12; ++y) rows[y].replace(4, 8, "########");
	for (int y = 8; y < 16; ++y) rows[y].replace(27, 9, "#########");
	for (int y = 16; y < 40; ++y) rows[y].replace(4, 44, std::string(44, '#'));
	auto       body  = Pack(rows, -30, 0);
	const auto found = FindHead(*AsPicture(body), HatPlace::Body);
	CHECK(found && found->top == -31 && found->middle == 1 && found->width == 9);

	// Data that the function does not expect.
	auto strange                  = Pack({ "#####", "#####", "#####", "#####" }, 0, 0);
	AsPicture(strange)->width     = 4;
	CHECK(!FindHead(*AsPicture(strange), HatPlace::Head));
	AsPicture(strange)->width = 5000;
	CHECK(!FindHead(*AsPicture(strange), HatPlace::Head));
	AsPicture(strange)->width = 5, AsPicture(strange)->flags = 1;
	CHECK(!FindHead(*AsPicture(strange), HatPlace::Head));
	auto thin = Pack({ "#    ", "#    ", "#    " }, 0, 0);
	CHECK(!FindHead(*AsPicture(thin), HatPlace::Body));
}

static uint8_t g_palette[768];
static auto __fastcall OpenFile(int, const char*, void** file, int) -> int { return *file = g_palette, 1; }
static void __fastcall ReadFileData(int, void* file, void* data, int size) { memcpy(data, file, size); }
static void __fastcall CloseFile(int, void*) {}

static void TestMonsters(const DrawApi& draw) {
	for (int i = 0; i < 768; ++i) g_palette[i] = static_cast<uint8_t>(i / 3);
	const TileApi     game { nullptr, OpenFile, ReadFileData, CloseFile };
	ChristmasMonsters monsters;
	auto              picture = Pack({ " ###### ", "########", "########", "########" }, -4, -40);
	PictureRequest    head {}, weapon {};
	head.component = COMPONENT_HEAD, head.picture = AsPicture(picture);
	weapon.component = COMPONENT_RIGHT_HAND, weapon.picture = AsPicture(picture);
	Unit skeleton {};
	skeleton.type = UNIT_MONSTER, skeleton.mode = 1;
	CHECK(!monsters.ColorsFor(&skeleton, weapon));  // not ready
	monsters.Prepare(game);

	const auto draws = [&](const PictureRequest& request) {
		g_lines = 0;
		monsters.AfterDrawing(draw, &skeleton, request, 300, 200, 0xFF);
		return g_lines > 0;
	};
	int hats = 0, candies = 0;
	for (skeleton.id = 0; skeleton.id < 2000; ++skeleton.id) {
		const bool hat = draws(head), candy = monsters.ColorsFor(&skeleton, weapon) != nullptr;
		CHECK(!draws(weapon) && !monsters.ColorsFor(&skeleton, head) && (hat || !candy));
		hats += hat, candies += candy;
	}
	CHECK(hats > 900 && hats < 1100 && candies > 400 && candies < 600);
	monsters.part = 100;
	CHECK(draws(head));
	skeleton.mode = MONSTER_DEAD;
	CHECK(!draws(head));
	skeleton.mode = 1, skeleton.type = 0;  // a player
	CHECK(!draws(head));
	skeleton.type = UNIT_MONSTER, skeleton.row = 63;  // a quill rat
	CHECK(!draws(head));
	skeleton.row = 0, monsters.part = 0;
	CHECK(!draws(head));
	CHECK(!monsters.ColorsFor(nullptr, weapon));
}

int main(int count, char** arguments) {
	DrawApi draw {};
	draw.line = DrawLine, draw.screenWidth = &g_width, draw.screenHeight = &g_height;
	TestPlaces();
	TestMonsters(draw);
	for (int x = -30; x < 680; x += 7)
		for (int y = -30; y < 500; y += 7) DrawHat(draw, x, y, x % 20, x % 2 == 0, y & 0xFF);  // also outside the screen
	if (count > 1) {
		memset(g_image, 0, sizeof(g_image));
		for (int i = 0; i < 6; ++i)
			for (int k = 0; k < 5; ++k) DrawHat(draw, 30 + i * 30, 30 + k * 26, 5 + k * 3, i % 2 == 0, 255 - i * 42);
		if (FILE* out = fopen(arguments[1], "wb")) fwrite(g_image, 1, sizeof(g_image), out), fclose(out);
	}
	puts(g_failures == 0 ? "hats: all tests passed" : "hats: tests failed");
	return g_failures != 0;
}
