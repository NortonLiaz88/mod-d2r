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

struct Room2 {  // a room of the map plan; it always exists
	uint32_t    unknown0[9];
	Room2*      next;
	uint32_t    unknown28[2];
	Room1*      room1;  // null while the room is not loaded
	int32_t     x, y;   // in tiles
	uint32_t    unknown3C[7];
	Level*      level;
	PresetUnit* presets;
};

struct Room1 {  // a loaded room
	uint32_t unknown0[4];
	Room2*   room2;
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
static_assert(offsetof(Room1, room2) == 0x10);
static_assert(offsetof(Level, firstRoom) == 0x10 && offsetof(Level, number) == 0x1D0);
static_assert(offsetof(AutomapCell, icon) == 4 && offsetof(AutomapCell, x) == 6 && offsetof(AutomapCell, y) == 8);
static_assert(offsetof(AutomapLayer, objects) == 0x10 && offsetof(LayerInfo, layer) == 8);

constexpr uint32_t PRESET_OBJECT        = 2;
constexpr uint32_t OBJECT_COUNT         = 573;    // higher numbers stand for random objects
constexpr size_t   OBJECT_AUTOMAP_FIELD = 0x1BC;  // the AutoMap column of a loaded objects.txt row
constexpr uint32_t LAST_OFFLINE_MODE    = 1;      // 0 and 1 are single player; the others are network games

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
};

constexpr uint32_t IMAGE_TIMESTAMP      = 0x574DDFBC;
constexpr uint32_t PEEK_MESSAGE_IMPORT  = 0x2CC480;  // where Game.exe keeps the address of PeekMessageA
constexpr uint32_t MAIN_LOOP_RETURN     = 0x051BD2;  // the call from the main loop, between two game steps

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
	return api;
}

}
