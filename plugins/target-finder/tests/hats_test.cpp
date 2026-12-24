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

// Packs a drawing like the game does, from the last row up.
static auto PackRows(const std::vector<std::string>& rows, int x, int y) -> std::vector<uint8_t> {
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

static auto Find(const Picture& picture, HatPlace place) -> std::optional<HeadPlace> {
	const auto canvas = Unpack(picture);
	return canvas ? FindHead(*canvas, place) : std::nullopt;
}

static void TestPlaces() {
	CHECK(GetHatPlace(0) == HatPlace::Head && GetHatPlace(19) == HatPlace::Body && GetHatPlace(141) == HatPlace::Body && GetHatPlace(522) == HatPlace::Head);
	CHECK(GetHatPlace(63) == HatPlace::None && GetHatPlace(149) == HatPlace::None && GetHatPlace(5000) == HatPlace::None);  // a quill rat, a chicken

	// A helmet with a thin horn.
	auto       helmet = PackRows({ "  #       ", "  #       ", "  ######  ", " ######## ", " ######## ", " ######## ", "  ######  " }, -5, -60);
	const auto head   = Find(*AsPicture(helmet), HatPlace::Head);
	CHECK(head && head->top == -64 && head->middle == 0 && head->width == 8);

	// A body with a raised arm at the side, 24 pixels from the middle.
	std::vector<std::string> rows(40, std::string(60, ' '));
	for (int y = 0; y < 12; ++y) rows[y].replace(4, 8, "########");
	for (int y = 8; y < 16; ++y) rows[y].replace(27, 9, "#########");
	for (int y = 16; y < 40; ++y) rows[y].replace(4, 44, std::string(44, '#'));
	auto       body  = PackRows(rows, -30, 0);
	const auto found = Find(*AsPicture(body), HatPlace::Body);
	CHECK(found && found->top == -31 && found->middle == 1 && found->width == 9);

	// Data that the function does not expect.
	auto strange                  = PackRows({ "#####", "#####", "#####", "#####" }, 0, 0);
	AsPicture(strange)->width     = 4;
	CHECK(!Find(*AsPicture(strange), HatPlace::Head));
	AsPicture(strange)->width = 5000;
	CHECK(!Find(*AsPicture(strange), HatPlace::Head));
	AsPicture(strange)->width = 5, AsPicture(strange)->flags = 1;
	CHECK(!Find(*AsPicture(strange), HatPlace::Head));
	auto thin = PackRows({ "#    ", "#    ", "#    " }, 0, 0);
	CHECK(!Find(*AsPicture(thin), HatPlace::Body));
}

static uint8_t g_palette[768];
static auto __fastcall OpenFile(int, const char*, void** file, int) -> int { return *file = g_palette, 1; }
static void __fastcall ReadFileData(int, void* file, void* data, int size) { memcpy(data, file, size); }
static void __fastcall CloseFile(int, void*) {}

static const std::vector<std::string> HEAD = { "   ####   ", " ######## ", "##########", "##########", "##########", "##########", " ######## ", " ######## ", "  ######  ", "   ####   " };

static void TestPainting() {
	auto       bytes    = PackRows(HEAD, -5, -40);
	const auto original = Unpack(*AsPicture(bytes));
	CHECK(original && original->left == -5 && original->top == -49 && original->At(0, 0) == Canvas::EMPTY && original->At(3, 0) == 200);
	const auto head = FindHead(*original, HatPlace::Head);
	CHECK(head);
	const HatColors colors { 1, 2, 3, 4, 5, 6, 11, 12, 13, 14, 15, 16 };
	for (const int side : { -1, 1 }) {
		const auto painted = PaintHat(*original, *head, head->width, side, colors);
		CHECK(painted);
		int red = 0, white = 0, kept = 0, sideways = 0;
		for (int y = 0; y < painted->height; ++y)
			for (int x = 0; x < painted->width; ++x) {
				const int color = painted->At(x, y), px = painted->left + x, py = painted->top + y;
				if (color >= 1 && color <= 6) ++red, sideways += px;
				if (color >= 11) color == 200 ? ++kept : ++white;
				if (py > head->top + 5) CHECK(color == (py <= -40 && px >= -5 && px < 5 ? original->At(px + 5, py + 49) : Canvas::EMPTY));  // the face stays
			}
		CHECK(red > 40 && white > 25 && kept > 45 && sideways * side > 0);

		// The packed picture is the same drawing.
		auto       packed   = Pack(*painted);
		const auto unpacked = Unpack(*AsPicture(packed));
		CHECK(unpacked && unpacked->pixels == painted->pixels && unpacked->left == painted->left && unpacked->top == painted->top);
		CHECK(AsPicture(packed)->size == static_cast<int>(packed.size() - 0x20) && !AsPicture(packed)->textures);
	}
	CHECK(!PaintHat(Canvas(-128, -255, 256, 256), { 120, -255, 10 }, 10, 1, colors));  // too large with the hat

	// Rows with more than 127 pixels or holes in a row.
	Canvas wide(-100, -2, 200, 3);
	for (int x = 0; x < 200; ++x) wide.At(x, 0) = 9, wide.At(x, 2) = x == 199 ? 7 : Canvas::EMPTY;
	auto packed = Pack(wide);
	CHECK(Unpack(*AsPicture(packed))->pixels == wide.pixels);
}

static void TestMonsters() {
	for (int i = 0; i < 768; ++i) g_palette[i] = static_cast<uint8_t>(i / 3);
	const TileApi     game { nullptr, OpenFile, ReadFileData, CloseFile, nullptr, nullptr };
	ChristmasMonsters monsters;
	auto              picture = PackRows(HEAD, -5, -40);
	int               loads   = 0;
	const auto        load    = [&] { return ++loads, AsPicture(picture); };
	PictureRequest    head {}, weapon {};
	head.component = COMPONENT_HEAD, weapon.component = COMPONENT_RIGHT_HAND;
	Unit skeleton {};
	skeleton.type = UNIT_MONSTER, skeleton.mode = 1;
	monsters.part = 100;
	CHECK(!monsters.ColorsFor(&skeleton, weapon) && !monsters.PictureFor(&skeleton, head, nullptr, load));  // not ready
	monsters.Prepare(game);
	monsters.part = 50;

	const auto wears = [&](const PictureRequest& request) { return monsters.PictureFor(&skeleton, request, nullptr, load) != nullptr; };
	int        hats = 0, candies = 0;
	for (skeleton.id = 0; skeleton.id < 2000; ++skeleton.id) {
		const bool hat = wears(head), candy = monsters.ColorsFor(&skeleton, weapon) != nullptr;
		CHECK(!wears(weapon) && !monsters.ColorsFor(&skeleton, head) && (hat || !candy));
		hats += hat, candies += candy;
	}
	CHECK(hats > 900 && hats < 1100 && candies > 400 && candies < 600);
	CHECK(loads == 2);  // one picture for each side of the tip

	monsters.part  = 100;
	head.direction = 16;
	auto* left     = monsters.PictureFor(&skeleton, head, nullptr, load);
	CHECK(left && left->version == 6 && left->directions == 1 && left->frames == 1 && left->picture->height > 10);
	const auto* textures = left ? left->picture->textures : nullptr;  // the game writes there
	CHECK(textures && reinterpret_cast<uint8_t*>(left->picture) - reinterpret_cast<const uint8_t*>(textures) == sizeof(PictureTextures));
	for (const auto& place : textures->places) CHECK(place.size == 0 && place.number == 0);
	CHECK(left == monsters.PictureFor(&skeleton, head, nullptr, load) && loads == 3);
	head.direction = 48;
	auto* right    = monsters.PictureFor(&skeleton, head, nullptr, load);
	CHECK(right && right != left);
	head.frame = 1;
	CHECK(monsters.PictureFor(&skeleton, head, nullptr, load) == right);  // the same drawing in another frame

	// A monster whose colors the game changes. The hat keeps its own.
	uint8_t colors[256];
	for (int i = 0; i < 256; ++i) colors[i] = static_cast<uint8_t>(i % 255 == 0 ? i : 255 - i);
	auto* changed = monsters.PictureFor(&skeleton, head, colors, load);
	CHECK(changed && changed != right);
	const auto plain = Unpack(*right->picture), other = Unpack(*changed->picture);
	int        checked = 0;
	for (size_t i = 0; i < plain->pixels.size(); ++i) {
		const int color = plain->pixels[i];
		const bool hat = color != Canvas::EMPTY && color != 200;
		CHECK((hat ? colors[other->pixels[i]] : other->pixels[i]) == color);
		checked += hat;
	}
	CHECK(checked > 60);

	const auto none = []() -> const Picture* { return nullptr; };
	head.frame      = 2;
	CHECK(!monsters.PictureFor(&skeleton, head, nullptr, none) && wears(head));  // loaded later
	skeleton.mode = MONSTER_DEAD;
	CHECK(!wears(head));
	skeleton.mode = 1, skeleton.type = 0;  // a player
	CHECK(!wears(head));
	skeleton.type = UNIT_MONSTER, skeleton.row = 63;  // a quill rat
	CHECK(!wears(head));
	skeleton.row = 0, monsters.part = 0;
	CHECK(!wears(head) && !monsters.ColorsFor(nullptr, weapon));
}

int main(int count, char** arguments) {
	TestPlaces();
	TestPainting();
	TestMonsters();
	if (count > 1) {  // heads of many sizes, 40 x 40 pixels each
		static uint8_t  image[120][400];
		const HatColors colors { 1, 44, 54, 62, 8, 10, 19, 195, 208, 30, 31, 255 };
		for (int i = 0; i < 30; ++i) {
			const int width = 6 + i % 10, side = i < 10 ? -1 : 1;
			Canvas    ball(-width / 2, -width * 5 / 4, width, width * 5 / 4);
			for (int y = 0; y < ball.height; ++y)
				for (int x = 0; x < width; ++x)
					if (std::hypot((x + 0.5) / width - 0.5, (y + 0.5) / ball.height - 0.5) < 0.52) ball.At(x, y) = static_cast<int16_t>(i < 20 ? 0x1A + (x + y) % 3 : 0x70);
			const auto painted = PaintHat(ball, *FindHead(ball, HatPlace::Head), width, side, colors);
			for (int y = 0; y < painted->height; ++y)
				for (int x = 0; x < painted->width; ++x) {
					const int px = i % 10 * 40 + 20 + painted->left + x, py = i / 10 * 40 + 38 + painted->top + y;
					if (painted->At(x, y) != Canvas::EMPTY && px >= 0 && px < 400 && py >= 0 && py < 120) image[py][px] = static_cast<uint8_t>(painted->At(x, y));
				}
		}
		if (FILE* out = fopen(arguments[1], "wb")) fwrite(image, 1, sizeof(image), out), fclose(out);
	}
	puts(g_failures == 0 ? "hats: all tests passed" : "hats: tests failed");
	return g_failures != 0;
}
