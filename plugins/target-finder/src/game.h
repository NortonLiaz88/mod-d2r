#pragma once
// The parts of Diablo II 1.14d (Game.exe 1.14.3.71) that this plugin uses.
// Addresses are offsets from the start of Game.exe. Each one was checked in the disassembly of that file.
#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace d2 {

struct Level;
struct Room1;

struct Act;  // only passed back to the game

struct PresetUnit {  // an object, monster or exit that the map places in a room
	uint32_t    unknown0;
	uint32_t    id;    // for objects, the row of objects.txt
	uint32_t    x;     // in subtiles, from the corner of the room
	PresetUnit* next;
	uint32_t    unknown10;
	uint32_t    type;
	uint32_t    y;
};

struct RoomTile {  // an exit of a room to another area
	struct Room2*   target;
	RoomTile*       next;
	uint32_t        unknown8[2];
	const uint32_t* warp;  // points to the row of lvlwarp.txt, which is also the id of the exit preset
};

struct Room2 {  // a room of the map plan; it always exists
	uint32_t    unknown0[2];
	Room2**     neighbors;  // the rooms around this one, which can belong to another area
	uint16_t    unknownC;
	uint16_t    loads;  // how many times the room was asked for by its position
	uint32_t    unknown10[5];
	Room2*      next;
	uint32_t    unknown28;
	uint32_t    neighborCount;
	Room1*      room1;  // null while the room is not loaded
	int32_t     x, y;   // in tiles
	uint32_t    unknown3C[4];
	RoomTile*   exits;
	uint32_t    unknown50[2];
	Level*      level;
	PresetUnit* presets;
};

struct Collision {  // which subtiles of a room block the way
	int32_t         x, y, width, height;  // in subtiles
	uint32_t        unknown10[4];
	const uint16_t* flags;
};

struct Room1 {  // a loaded room
	uint32_t   unknown0[4];
	Room2*     room2;
	uint32_t   unknown14[3];
	Collision* collision;
};

struct Level {
	uint32_t unknown0[4];
	Room2*   firstRoom;
	uint32_t unknown14[111];
	uint32_t number;  // the row of levels.txt
};

struct AutomapCell {
	uint32_t     unknown0;
	uint16_t     icon;
	int16_t      x, y;
	uint16_t     unknownA;
	AutomapCell* children[2];
};

struct AutomapLayer {
	uint32_t     number;
	uint32_t     unknown4;
	AutomapCell* floors;
	AutomapCell* walls;
	AutomapCell* objects;
};

struct LayerInfo {  // a row of leveldefs
	uint32_t unknown0[2];
	uint32_t layer;
};

struct Unit;

static_assert(offsetof(PresetUnit, type) == 0x14 && offsetof(PresetUnit, y) == 0x18);
static_assert(offsetof(Room2, next) == 0x24 && offsetof(Room2, room1) == 0x30 && offsetof(Room2, x) == 0x34);
static_assert(offsetof(Room2, level) == 0x58 && offsetof(Room2, presets) == 0x5C);
static_assert(offsetof(Room2, neighbors) == 0x08 && offsetof(Room2, neighborCount) == 0x2C && offsetof(Room2, exits) == 0x4C);
static_assert(offsetof(Room2, loads) == 0x0E);
static_assert(offsetof(RoomTile, warp) == 0x10 && offsetof(Collision, flags) == 0x20);
static_assert(offsetof(Room1, room2) == 0x10 && offsetof(Room1, collision) == 0x20);
static_assert(offsetof(Level, firstRoom) == 0x10 && offsetof(Level, number) == 0x1D0);
static_assert(offsetof(AutomapCell, icon) == 4 && offsetof(AutomapCell, x) == 6 && offsetof(AutomapCell, y) == 8);
static_assert(offsetof(AutomapLayer, objects) == 0x10 && offsetof(LayerInfo, layer) == 8);

constexpr uint32_t PRESET_MONSTER       = 1;
constexpr uint32_t PRESET_OBJECT        = 2;
constexpr uint32_t PRESET_EXIT          = 5;
constexpr uint32_t OBJECT_COUNT         = 573;    // higher numbers stand for random objects
constexpr size_t   OBJECT_AUTOMAP_FIELD = 0x1BC;  // the AutoMap column of a loaded objects.txt row
constexpr size_t   OBJECT_ACTION_FIELD  = 0x1B3;  // the OperateFn column, one byte
constexpr uint8_t  ACTION_WAYPOINT      = 23;
constexpr size_t   LEVEL_NAME_FIELD     = 0x16E;  // the area name in the language of the game, in a loaded levels.txt row
constexpr uint16_t BLOCKS_WALKING       = 1;      // a flag of Collision
constexpr uint32_t LAST_OFFLINE_MODE    = 1;      // 0 and 1 are single player; the others are network games

// The game's tables of monsters. A monster preset holds a row of monstats.txt or, after those,
// a row of superuniques.txt or, after those, a row of monplace.txt.
constexpr size_t MONSTERS = 0xA78, MONSTER_COUNT = 0xA80, MONSTER_SIZE = 0x1A8, MONSTER_TITLE = 6;
constexpr size_t SUPER_UNIQUES = 0xAD4, SUPER_UNIQUE_COUNT = 0xADC, SUPER_UNIQUE_SIZE = 0x34, SUPER_UNIQUE_TITLE = 2;

// Everything the plugin reads or calls in the game. Tests replace it with a small fake game.
struct Api {
	Unit*(__stdcall* getPlayer)();
	Room1*(__stdcall* getUnitRoom)(Unit*);
	void(__stdcall* addRoom)(Act*, uint32_t level, int x, int y, Room1*);
	void(__stdcall* removeRoom)(Act*, uint32_t level, int x, int y, Room1*);
	void(__stdcall* revealRoom)(Room1*, uint32_t evenIfUnseen, AutomapLayer*);
	AutomapCell*(__fastcall* newCell)();
	void(__fastcall* addCell)(AutomapCell*, AutomapCell** tree);
	LayerInfo*(__fastcall* getLayerInfo)(uint32_t level);
	const uint8_t*(__stdcall* getObjectRow)(uint32_t id);
	void(__fastcall* print)(const wchar_t* text, int color);
	Act**          act;
	AutomapLayer** layer;
	uint32_t*      mode;
	const uint8_t*(__stdcall* getLevelRow)(uint32_t level);
	const wchar_t*(__fastcall* getString)(uint16_t index);
	const uint8_t** tables;
};

// What the plugin uses to draw one frame.
struct DrawApi {
	void(__fastcall* text)(const wchar_t* text, int x, int y, int color, int center);
	int(__fastcall* setFont)(int font);  // returns the previous font
	int(__fastcall* textWidth)(const wchar_t* text);
	void(__stdcall* line)(int x1, int y1, int x2, int y2, int paletteColor, int alpha);
	int(__stdcall* unitX)(Unit*);  // in pixels of the world, like the camera
	int(__stdcall* unitY)(Unit*);
	int(__stdcall* cameraX)();
	int(__stdcall* cameraY)();
	int *screenWidth, *screenHeight;
	int *automapOn, *automapScale, *automapX, *automapY;
	RECT* automapArea;
};

// The first bytes of each function. If they differ, this is another version of the game.
struct Check {
	uint32_t offset;
	uint8_t  bytes[12];
};

constexpr Check CHECKS[] = {
	{ 0x063DD0, { 0xA1, 0x70, 0x6A, 0x7A, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x220BB0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x1F, 0x68, 0x96 } },
	{ 0x21A070, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x1F, 0x68, 0xD7 } },
	{ 0x21A0C0, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x1F, 0x68, 0xE9 } },
	{ 0x058F40, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56, 0x8B, 0x75, 0x08, 0x33 } },
	{ 0x057C30, { 0x8B, 0x0D, 0x5C, 0x51, 0x7A, 0x00, 0x8B, 0xC1, 0x99, 0x53, 0x56, 0x8B } },
	{ 0x057B00, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x53, 0x56, 0x8B, 0x32, 0x33, 0xDB } },
	{ 0x21E470, { 0x8B, 0xC1, 0x85, 0xC0, 0x7C, 0x1B, 0x8B, 0x0D, 0x04, 0x43, 0x74, 0x00 } },
	{ 0x240E90, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x3B, 0x05, 0x74, 0xD4, 0x96, 0x00 } },
	{ 0x09E3A0, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00, 0x53, 0x56, 0x57 } },
	{ 0x051BCC, { 0xFF, 0x15, 0x80, 0xC4, 0x6C, 0x00, 0x85, 0xC0, 0x74, 0x46, 0x6A, 0x00 } },
	{ 0x21DB70, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x7E, 0x1E, 0x8B, 0x0D } },
	{ 0x124A30, { 0x56, 0x8B, 0xF1, 0x66, 0x81, 0xFE, 0x20, 0x4E, 0x72, 0x27, 0x8B, 0x0D } },
	{ 0x102320, { 0x55, 0x8B, 0xEC, 0x53, 0x8B, 0x5D, 0x10, 0x56, 0x33, 0xC0, 0x85, 0xDB } },
	{ 0x102EF0, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x5C, 0x53, 0x57, 0x8B, 0x3D, 0xFC, 0xDF } },
	{ 0x101820, { 0x56, 0x8B, 0xF1, 0xE8, 0xD8, 0x4F, 0x02, 0x00, 0x8B, 0xCE, 0x8B, 0xD0 } },
	{ 0x0F6380, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x1C, 0x8B, 0x4D, 0x18, 0x8B, 0x55, 0x14 } },
	{ 0x220650, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x1F, 0x68, 0x75 } },
	{ 0x2206B0, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x1F, 0x68, 0x8A } },
	{ 0x05AFC0, { 0xA1, 0x0C, 0x52, 0x7A, 0x00, 0x2B, 0x05, 0x14, 0x52, 0x7A, 0x00, 0xC3 } },
	{ 0x05AFD0, { 0xA1, 0x08, 0x52, 0x7A, 0x00, 0x83, 0xC0, 0xF8, 0xC3, 0xCC, 0xCC, 0xCC } },
	{ 0x056FAA, { 0xE8, 0x61, 0xE5, 0xFF, 0xFF, 0xE8, 0x8C, 0xC3, 0x03, 0x00, 0x39, 0x1D } },
};

constexpr uint32_t IMAGE_TIMESTAMP      = 0x574DDFBC;
constexpr uint32_t PEEK_MESSAGE_IMPORT  = 0x2CC480;  // where Game.exe keeps the address of PeekMessageA
constexpr uint32_t MAIN_LOOP_RETURN     = 0x051BD2;  // the call from the main loop, between two game steps
constexpr uint32_t DRAW_CALL            = 0x056FAA;  // a call made in each frame after the automap and before the panels
constexpr uint32_t DRAW_CALL_TARGET     = 0x055510;

inline auto LoadApi(uintptr_t base) -> Api {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	Api        api {};
	at(api.getPlayer, 0x063DD0);
	at(api.getUnitRoom, 0x220BB0);
	at(api.addRoom, 0x21A070);
	at(api.removeRoom, 0x21A0C0);
	at(api.revealRoom, 0x058F40);
	at(api.newCell, 0x057C30);
	at(api.addCell, 0x057B00);
	at(api.getLayerInfo, 0x21E470);
	at(api.getObjectRow, 0x240E90);
	at(api.print, 0x09E3A0);
	at(api.act, 0x3A0634);
	at(api.layer, 0x3A5164);
	at(api.mode, 0x3A0610);
	at(api.getLevelRow, 0x21DB70);
	at(api.getString, 0x124A30);
	at(api.tables, 0x344304);
	return api;
}

inline auto LoadDrawApi(uintptr_t base) -> DrawApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	DrawApi    api {};
	at(api.text, 0x102320);
	at(api.setFont, 0x102EF0);
	at(api.textWidth, 0x101820);
	at(api.line, 0x0F6380);
	at(api.unitX, 0x220650);
	at(api.unitY, 0x2206B0);
	at(api.cameraX, 0x05AFC0);
	at(api.cameraY, 0x05AFD0);
	at(api.screenWidth, 0x31146C);
	at(api.screenHeight, 0x311470);
	at(api.automapOn, 0x3A27E8);
	at(api.automapScale, 0x311254);
	at(api.automapX, 0x3A5198);
	at(api.automapY, 0x3A519C);
	at(api.automapArea, 0x3A51C8);
	return api;
}

}
