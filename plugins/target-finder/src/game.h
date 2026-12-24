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

struct Unit;

struct Room1 {  // a loaded room
	Room1**    neighbors;  // the loaded rooms around this one, and itself
	uint32_t   unknown4[3];
	Room2*     room2;
	uint32_t   unknown14[3];
	Collision* collision;
	uint32_t   neighborCount;
	uint32_t   unknown28[19];
	Unit*      firstUnit;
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

struct ItemGrid {  // the squares of one part of an inventory
	uint32_t unknown0[2];
	uint8_t  width, height;
	Unit**   items;  // one for each square; null is a free square
};

struct Inventory {
	uint32_t  unknown0[5];
	ItemGrid* grids;
	int32_t   gridCount;
};

struct SkillRow {
	uint16_t id;
	uint16_t unknown2;
	uint32_t flags;
};

struct Skill {  // one that a character has
	const SkillRow* row;
	Skill*          next;
	uint32_t        unknown8[11];
	int32_t         item;  // the id of the one that gives it, or -1
};

struct SkillList {
	uint32_t unknown0[2];
	Skill *  left, *right;  // of the buttons of the mouse
};

struct Unit {  // a character, monster, object or item
	uint32_t   type;
	uint32_t   row;  // of the table for its type
	uint32_t   unknown8;
	uint32_t   id;
	uint32_t   mode;
	const char* name;  // of a player, at the start of more data
	uint32_t   unknown18[18];
	Inventory* inventory;
	uint32_t   unknown64[17];
	SkillList* skills;
	uint32_t   unknownAC[15];
	Unit*      nextInRoom;
};

static_assert(offsetof(Unit, id) == 0x0C && offsetof(Unit, mode) == 0x10);
static_assert(offsetof(Unit, inventory) == 0x60 && offsetof(Unit, nextInRoom) == 0xE8);
static_assert(offsetof(Unit, skills) == 0xA8 && offsetof(Skill, item) == 0x34 && offsetof(SkillList, right) == 0x0C);
static_assert(offsetof(Inventory, grids) == 0x14 && offsetof(Inventory, gridCount) == 0x18);
static_assert(offsetof(ItemGrid, width) == 8 && offsetof(ItemGrid, items) == 0x0C && sizeof(ItemGrid) == 0x10);
static_assert(offsetof(PresetUnit, type) == 0x14 && offsetof(PresetUnit, y) == 0x18);
static_assert(offsetof(Room2, next) == 0x24 && offsetof(Room2, room1) == 0x30 && offsetof(Room2, x) == 0x34);
static_assert(offsetof(Room2, level) == 0x58 && offsetof(Room2, presets) == 0x5C);
static_assert(offsetof(Room2, neighbors) == 0x08 && offsetof(Room2, neighborCount) == 0x2C && offsetof(Room2, exits) == 0x4C);
static_assert(offsetof(Room2, loads) == 0x0E);
static_assert(offsetof(RoomTile, warp) == 0x10 && offsetof(Collision, flags) == 0x20);
static_assert(offsetof(Room1, room2) == 0x10 && offsetof(Room1, collision) == 0x20);
static_assert(offsetof(Room1, neighborCount) == 0x24 && offsetof(Room1, firstUnit) == 0x74);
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

constexpr uint32_t UNIT_MONSTER = 1, UNIT_ITEM = 4;  // townspeople and mercenaries are monsters too
constexpr uint32_t PLAYER_NEUTRAL = 1, PLAYER_WALKS = 2, PLAYER_RUNS = 3, PLAYER_IS_HIT = 4, PLAYER_NEUTRAL_IN_TOWN = 5, PLAYER_WALKS_IN_TOWN = 6;
constexpr uint32_t SKILL_PASSIVE = 1 << 4, SKILL_AURA = 1 << 5, SKILL_IN_TOWN = 1 << 8;  // flags of a skill
constexpr uint32_t MONSTER_DYING = 0, MONSTER_DEAD = 12;  // modes of a monster
constexpr int      ALIGNMENT_GOOD = 2;                     // the mercenary and the summoned creatures
constexpr uint32_t ITEM_STORED = 0, ITEM_ON_GROUND = 3, ITEM_FALLING = 5;  // modes of an item
constexpr uint8_t  PAGE_BACKPACK    = 0;
constexpr int      BACKPACK_GRID    = 2;  // in Inventory::grids
constexpr int      BELT_SLOTS = 16, BELT_COLUMNS = 4;
constexpr int      STAT_LIFE = 6, STAT_MANA = 8, STAT_LEVEL = 12, STAT_EXPERIENCE = 13, STAT_GOLD = 14, STAT_QUANTITY = 70;
constexpr uint8_t  PAGE_CUBE = 3, PAGE_STASH = 4;
constexpr uint32_t COMMAND_PICK_UP     = 0x16;  // unit type, unit id, 0 for the belt or backpack
constexpr uint32_t COMMAND_MOVE_TO_BELT = 0x63;  // unit id
constexpr uint32_t COMMAND_HOLD_FROM_BELT     = 0x24;  // unit id; the item goes to the cursor
constexpr uint32_t COMMAND_HOLD_FROM_BACKPACK = 0x19;  // unit id
constexpr uint32_t COMMAND_PLACE_IN_BELT      = 0x23;  // unit id, slot
constexpr uint32_t COMMAND_PLACE_IN_BACKPACK  = 0x18;  // unit id, column, row, page
constexpr uint32_t COMMAND_SELECT_SKILL       = 0x3C;  // skill id, and the id of its item or -1
constexpr uint32_t COMMAND_USE_FROM_BACKPACK  = 0x20;  // unit id, and the place of the character
constexpr uint32_t COMMAND_DROP               = 0x17;  // unit id; from the cursor to the ground
constexpr int      BODY_BELT      = 8;  // the place of the worn belt
constexpr uint32_t NO_BELT        = 2;  // the row of belts.txt for a character without a belt
constexpr uint32_t BLOCKS_PICKING_UP = 0x804;  // the flags of Collision that the game tests before it picks up an item
constexpr int      PICK_UP_DISTANCE  = 4;      // in subtiles; from farther away, the game makes the character walk
// Panels that are open when their value is not 0: inventory, conversation, menu, shop, waypoint, trade, stash and cube.
constexpr int PANEL_INVENTORY = 0x01;
constexpr int PANELS[] = { PANEL_INVENTORY, 0x08, 0x09, 0x0C, 0x14, 0x17, 0x19, 0x1A };

// The ones that cover the left half of the screen: character, conversation, shop, quests, waypoint, party, trade, stash, cube and mercenary.
constexpr int LEFT_PANELS[] = { 0x02, 0x08, 0x0C, 0x0F, 0x14, 0x16, 0x17, 0x19, 0x1A, 0x24 };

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
	int *mouseX, *mouseY;  // on the screen of the game, also when a renderer makes the window larger
};

struct BeltRow {  // a row of belts.txt
	uint32_t unknown0;
	uint8_t  slotCount;
	uint8_t  unknown5[259];
};

static_assert(sizeof(BeltRow) == 0x108);

// What the plugin uses to read and move items.
struct ItemApi {
	Unit*(__stdcall* getCursorItem)(Inventory*);
	Unit*(__stdcall* getFirstItem)(Inventory*);
	Unit*(__stdcall* getNextItem)(Unit*);
	uint8_t(__stdcall* getPage)(Unit*);   // where a stored item is
	uint32_t(__stdcall* getCode)(Unit*);  // the code of the item in weapons.txt, armor.txt or misc.txt
	Unit*(__stdcall* getBeltItem)(Inventory*, int slot);
	int(__stdcall* findBeltSlot)(Inventory*, Unit*, int* slot);  // returns 0 when the belt has no place for the item
	int(__stdcall* getMaxLife)(Unit*);
	int(__stdcall* getMaxMana)(Unit*);
	int(__stdcall* getStat)(Unit*, int stat, int layer);
	int(__stdcall* getDistance)(Unit*, Unit*);
	int(__stdcall* isBlocked)(Unit*, Unit*, uint32_t flags);
	int(__fastcall* isBusy)(Unit*);  // the game is already using this item
	void(__fastcall* sendId)(uint32_t command, uint32_t id);
	void(__fastcall* sendUnit)(uint32_t command, uint32_t type, uint32_t id, uint32_t option);
	const uint32_t* panels;
	void(__fastcall* sendIdAndSlot)(uint32_t command, uint32_t id, uint32_t slot);
	void(__fastcall* sendIdAndPlace)(uint32_t command, uint32_t id, uint32_t x, uint32_t y, uint32_t page);
	Unit*(__stdcall* getWornItem)(Inventory*, int place);
	uint32_t(__stdcall* getBeltType)(Unit*);  // the row of belts.txt for a belt
	void(__stdcall* getBeltRow)(uint32_t type, int wideScreen, BeltRow* row);
	int(__stdcall* getGoldLimit)(Unit*);  // the most gold that the character can carry
	int(__stdcall* getAlignment)(Unit*);  // of a monster
};

#pragma pack(push, 1)
struct TileSet;

struct TileBlock {  // a part of the picture of a tile
	int16_t  x, y;
	int16_t  texture;  // of the 3D renderers, or 0
	uint8_t  unknown6[2];
	uint16_t format;
	uint16_t size;  // of the data, in bytes
	uint8_t  unknownC[4];
	uint8_t* data;
};

struct Tile {
	int32_t     direction;
	uint8_t     unknown4[0x10];
	int32_t     orientation;  // what kind of tile it is
	uint8_t     unknown18[0x34];
	int32_t     dataSize;  // of the blocks and their data together
	int32_t     blockCount;
	TileBlock*  blocks;  // null until the game needs the tile
	const char* path;    // of the DT1 file
	void*       cacheEntry;
};
#pragma pack(pop)

struct TilePlace {  // a tile in the world
	int32_t x, y;
};

struct TileFile {
	uint8_t unknown0[0x10C];
	int32_t tileCount;
	Tile*   tiles;
};

struct TileSet {  // a loaded DT1 file
	uint8_t   unknown0[0x104];
	TileFile* file;
	uint32_t  unknown108;
	TileSet*  next;
};

static_assert(offsetof(TileFile, tiles) == 0x110 && offsetof(TileSet, next) == 0x10C);
static_assert(sizeof(TileBlock) == 0x14 && offsetof(TileBlock, format) == 8 && offsetof(TileBlock, data) == 0x10);
static_assert(offsetof(Tile, orientation) == 0x14 && offsetof(Tile, dataSize) == 0x4C && offsetof(Tile, blocks) == 0x54 && sizeof(Tile) == 0x60);

constexpr int32_t  TILE_FLOOR = 0, TILE_SHADOW = 13, TILE_TREE = 14, TILE_ROOF = 15;  // Tile::orientation
constexpr uint16_t TILE_BLOCK_DIAMOND = 1;                          // TileBlock::format of a floor
constexpr size_t   MAX_TILE_PATH      = 260;
constexpr size_t   LEVEL_MONSTERS_FIELD = 0x16;  // MonLvl1Ex to MonLvl3Ex of a loaded levels.txt row, two bytes for each difficulty
constexpr size_t   LEVEL_INSIDE_FIELD = 8;  // the IsInside column of a loaded levels.txt row, one byte

// What the Christmas theme uses, besides DrawApi.
struct TileApi {
	void(__stdcall* finishTile)(Tile*);  // makes the addresses of the blocks after the data is read
	int(__fastcall* openFile)(int, const char* path, void** file, int quiet);
	void(__fastcall* readFile)(int, void* file, void* data, int size);
	void(__fastcall* closeFile)(int, void* file);
	TileSet** tileSets;  // the first of the loaded ones
	void(__fastcall** releaseTextures)(Tile*);  // points to the function of the 3D renderer, or to null
};

struct PictureTextures {  // of the 3D renderers, which write here and need zeros at first
	struct {
		uint32_t size, number;  // which texture, or zeros
	} places[4];  // for the ways to draw a picture
	uint32_t spare[8];
};

struct Picture {  // one frame of an animation, ready to draw
	uint32_t flags;
	int32_t  width, height;
	int32_t  x, y;  // from the point where it is drawn to its left side and its last row
	uint32_t unknown14;
	PictureTextures* textures;  // the 3D renderers stop the game if it is null
	int32_t  size;     // of the data, in bytes
	uint8_t  data[1];
};

#pragma pack(push, 1)
struct PictureFile {  // an animation, like a loaded DC6 file
	uint32_t version;
	uint32_t flags, format, unknownC;
	uint32_t directions, frames;
	Picture* picture;  // the first one of directions * frames
};
#pragma pack(pop)

constexpr uint32_t PICTURE_FILE_VERSION = 6;

struct PictureRequest {  // the game fills it to draw one part of a unit
	uint32_t frame;
	uint8_t  unknown4;
	uint8_t  component;
	uint8_t  unknown6[0x16];
	uint32_t componentCode, armorCode;
	uint8_t  unknown24[0x10];
	PictureFile* file;  // null for units, whose pictures the game finds by the codes
	uint32_t unknown38;
	Picture* picture;  // set while the game draws it
	uint32_t direction;
	uint32_t unknown44;
};

static_assert(offsetof(Picture, data) == 0x20 && offsetof(PictureRequest, component) == 5 && offsetof(PictureRequest, picture) == 0x3C);
static_assert(offsetof(PictureRequest, componentCode) == 0x1C && offsetof(PictureRequest, file) == 0x34 && sizeof(PictureRequest) == 0x48);
static_assert(offsetof(Picture, textures) == 0x18 && offsetof(PictureFile, picture) == 0x18);

constexpr uint8_t COMPONENT_HEAD = 0, COMPONENT_BODY = 1, COMPONENT_RIGHT_HAND = 5, COMPONENT_LEFT_HAND = 6;

struct QuestLog {
	const uint8_t* flags;
};

// Where the squares of the open backpack are on the screen, for the size of the screen now.
struct GridLayout {
	uint8_t  columns, rows;
	uint16_t unknown2;
	int      left, right, top, bottom;
	uint8_t  squareWidth, squareHeight;
};

struct InventoryRow {  // of inventory.txt
	int32_t    left, right, top, bottom;  // of the panel
	GridLayout grid;
	uint8_t    unknown28[0xC8];  // the places for worn items
};

static_assert(offsetof(InventoryRow, grid) == 0x10 && sizeof(InventoryRow) == 0xF0);
static_assert(offsetof(GridLayout, left) == 4 && offsetof(GridLayout, squareWidth) == 0x14);

// What the lines of status use, besides ItemApi.
struct StatusApi {
	uint32_t(__stdcall* getExperience)(int character, int level);  // the total that ends this level
	uint32_t(__stdcall* getMaxLevel)(int character);
	int *lifeNumbers, *manaNumbers;  // 1 shows them at any moment, and 0 only under the mouse; a click on the globe changes it
};

#pragma pack(push, 1)
struct GameKey {  // a choice of the player in the options of the game
	uint32_t action;
	uint16_t code;  // of Windows for a key, 0xFFFF for none, and more than 0xFF for a mouse button
	uint32_t isSecond;
};
#pragma pack(pop)
static_assert(sizeof(GameKey) == 10);
constexpr int KEY_COUNT = 114;

struct SkillApi {
	void(__fastcall* selectSkill)(int slot);
	int(__fastcall* clickWorld)(int action, int x, int y, int keys);  // returns 1 while the game should repeat it
	int(__stdcall* getClickKeys)();                                  // whether Shift and Ctrl change the click
	void(__stdcall* setRightSkill)(Unit*, int id, int item);          // only on the screen; the command does the rest
	void(__fastcall* sendIdAndSlot)(uint32_t command, uint32_t id, uint32_t slot);
	int*           lastSlot;     // the slot of the last skill that a key selected
	int*           isLeftSkill;  // by slot
	int *          leftHeld, *rightHeld, *released, *waiting, *lastButton;
	const int*     openPanels;  // 1 on the right, 2 on the left, 3 on both sides
	const int*     chatOn;
	const GameKey* keys;
};

// What the loot filter uses, besides ItemApi and HintApi.
struct LootApi {
	int(__stdcall* getItemLevel)(Unit*);
	void(__fastcall* writeName)(Unit*, wchar_t* text, int size);  // of an item on the ground; without a text, draws it at the mouse
	void(__fastcall* drawLabel)(const wchar_t* text, int x, int y, int color, int center);
	int(__fastcall* playSound)(int sound, Unit*, int, int, int);
	const int *labelX, *labelY;  // where writeName draws
};

// What the item hints use, besides ItemApi.
struct HintApi {
	uint32_t(__stdcall* getQuality)(Unit*);
	uint32_t(__stdcall* getFlags)(Unit*, uint32_t mask, int line, const char* file);
	uint32_t(__stdcall* getType)(Unit*);         // the row of itemtypes.txt
	int(__stdcall* isType)(Unit*, int type);     // also true for the types that include it
	const uint8_t*(__stdcall* getItemRow)(uint32_t row);
	void(__stdcall* getBodyPlaces)(Unit*, uint8_t* first, uint8_t* second);
	int(__stdcall* canWear)(Unit* item, Unit* player, int alreadyWorn, int* strength, int* dexterity, int* level);
	int(__stdcall* getPrice)(Unit* player, Unit* item, int difficulty, const QuestLog* quests, uint32_t merchant, int kind);
	void(__fastcall* getName)(Unit*, wchar_t* text, int size);
	void(__stdcall* box)(int x1, int y1, int x2, int y2, int paletteColor, int alpha);
	const uint8_t* difficulty;
	const GridLayout* backpack;
};

// The first bytes of each function. If they differ, this is another version of the game.
struct Check {
	uint32_t offset;
	uint8_t  bytes[12];
};

// These are only for the stamina and the cube. If another mod changed one of them, only that part stays off.
// PlugY stops the game when a place that it wants to change is not the original one. It changes the call at 0x25C0F7, which
// loads inventory.txt, so the plugin uses the call of the function around it.
constexpr uint32_t STAMINA_CALL = 0x17F304, STAMINA_CALL_TARGET = 0x2272B0;              // changes a value of a unit, for one step of a run
constexpr uint32_t INVENTORY_TABLE_CALL = 0x21945B, INVENTORY_TABLE_CALL_TARGET = 0x25B660;  // loads inventory.txt
constexpr uint32_t INVENTORY_ROWS = 0x56D4F4, INVENTORY_ROW_COUNT = 0x56D4F0;
constexpr uint32_t CUBE_PANEL_CALL = 0x08EF8D, CUBE_PANEL_CALL_TARGET = 0x0F6480;        // draws the last part of the panel of the cube
constexpr uint32_t CUBE_LAYOUT = 0x3BCB70, SAVE_FOLDER_FUNCTION = 0x007050;
constexpr int      CUBE_ROW = 9, CUBE_GRID = 5;  // of inventory.txt, and of the grids of a character
constexpr uint32_t ITEM_SIMPLE = 0x200000;       // a flag

constexpr Check STAMINA_CHECK = { STAMINA_CALL, { 0xE8, 0xA7, 0x7F, 0x0A, 0x00, 0x6A, 0x00, 0x6A, 0x0A, 0x57, 0xE8, 0x6D } };
// How the game uses the cube. The first function gets the player in esi and looks for a recipe, and the second one makes it.
constexpr uint32_t TRANSMUTE_CALL = 0x166AF7, TRANSMUTE_CALL_TARGET = 0x1665F0, RECIPE_CALL = 0x166A99, RECIPE_CALL_TARGET = 0x165AB0;
constexpr uint32_t CUBE_PAGE_CALLS[] = { 0x164F6D, 0x164FF2, 0x1650C2 };  // of ItemApi::getPage, to remove, count and compare the ingredients
constexpr uint8_t  CUBE_PAGE = 3, NO_PAGE = 0xFF;

constexpr Check TRANSMUTE_CHECKS[] = {
	{ TRANSMUTE_CALL, { 0xE8, 0xF4, 0xFA, 0xFF, 0xFF, 0x5E, 0x8B, 0xE5, 0x5D, 0xC3, 0x8D, 0x45 } },
	{ RECIPE_CALL, { 0xE8, 0x12, 0xF0, 0xFF, 0xFF, 0x5F, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x04 } },
	{ CUBE_PAGE_CALLS[0], { 0xE8, 0xDE, 0x32, 0x0C, 0x00, 0x3C, 0x03, 0x75, 0x3C, 0x6A, 0x01, 0x6A } },
	{ CUBE_PAGE_CALLS[1], { 0xE8, 0x59, 0x32, 0x0C, 0x00, 0x3C, 0x03, 0x75, 0x03, 0x83, 0xC3, 0x01 } },
	{ CUBE_PAGE_CALLS[2], { 0xE8, 0x89, 0x31, 0x0C, 0x00, 0x3C, 0x03, 0x0F, 0x85, 0x78, 0x07, 0x00 } },
};
constexpr Check CUBE_PANEL_CHECK = { CUBE_PANEL_CALL, { 0xE8, 0xEE, 0x74, 0x06, 0x00, 0x39, 0x3D, 0x10, 0xCC, 0x7B, 0x00, 0x8A } };
constexpr Check CUBE_CHECKS[] = {
	{ INVENTORY_TABLE_CALL, { 0xE8, 0x00, 0x22, 0x04, 0x00, 0x8B, 0xCF, 0xE8, 0x99, 0x12, 0x05, 0x00 } },
	{ SAVE_FOLDER_FUNCTION, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x10, 0x02, 0x00, 0x00, 0xA1, 0xE0, 0x9D } },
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
	{ 0x23C1E0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x06, 0x33, 0xC0 } },
	{ 0x23B2C0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x06, 0x33, 0xC0 } },
	{ 0x23DFA0, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x06, 0x33, 0xC0 } },
	{ 0x228250, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x13, 0x83, 0x38 } },
	{ 0x228590, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x1F, 0x68, 0x1A } },
	{ 0x23C7F0, { 0x55, 0x8B, 0xEC, 0x57, 0x8B, 0x7D, 0x08, 0x85, 0xFF, 0x74, 0x2E, 0x81 } },
	{ 0x23C600, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x18, 0x01, 0x00, 0x00, 0xA1, 0xE0, 0x9D } },
	{ 0x225D10, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x04, 0x5D, 0xC2 } },
	{ 0x225D60, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x04, 0x5D, 0xC2 } },
	{ 0x225480, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x04, 0x5D, 0xC2 } },
	{ 0x241530, { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0x8B, 0x7D, 0x0C, 0x8B, 0x07, 0x83 } },
	{ 0x222B50, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x53, 0x56, 0x8B, 0x75, 0x08, 0x33 } },
	{ 0x0C2240, { 0x6A, 0x02, 0x51, 0xE8, 0x18, 0x35, 0x16, 0x00, 0x85, 0xC0, 0x74, 0x06 } },
	{ 0x078680, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x57, 0x8D, 0x45, 0xF8, 0x50, 0xBF } },
	{ 0x0786D0, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x8B, 0x45, 0x08, 0x57, 0x89, 0x55 } },
	{ 0x0786A0, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x8B, 0x45, 0x08, 0x57, 0x88, 0x4D } },
	{ 0x078700, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x8B, 0x45, 0x08, 0x57, 0x89, 0x45 } },
	{ 0x23BDE0, { 0x55, 0x8B, 0xEC, 0x57, 0x8B, 0x7D, 0x08, 0x85, 0xFF, 0x75, 0x07, 0x33 } },
	{ 0x221ED0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x05, 0x83, 0x38 } },
	{ 0x260CB0, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x8B, 0x15, 0xF8, 0xD4, 0x96, 0x00 } },
	{ 0x222E70, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x6A, 0x00, 0x6A, 0x0C, 0x50, 0xE8 } },
	{ 0x2259B0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x06, 0x33, 0xC0 } },
	{ 0x227E70, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x12, 0x83, 0x38 } },
	{ 0x2280A0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x16, 0x83, 0x38 } },
	{ 0x229BB0, { 0x55, 0x8B, 0xEC, 0x53, 0x8B, 0x5D, 0x08, 0x85, 0xDB, 0x75, 0x07, 0x33 } },
	{ 0x2335F0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x3B, 0x05, 0x58, 0xCA, 0x96, 0x00 } },
	{ 0x22EAF0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x14, 0x83, 0xEC, 0x1C, 0x53, 0x33, 0xDB } },
	{ 0x22EA80, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x53, 0x83, 0x38 } },
	{ 0x22FDC0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x1C, 0x8B, 0x4D, 0x18, 0x8B, 0x55, 0x14 } },
	{ 0x08C060, { 0x55, 0x8B, 0xEC, 0xB8, 0xD8, 0x1B, 0x00, 0x00, 0xE8, 0x43, 0x71, 0x1F } },
	{ 0x0F6300, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x56, 0x8B, 0x75, 0x10, 0x3B, 0xF1 } },
	{ 0x22B400, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x75, 0x1F, 0x68, 0x7D } },
	{ 0x04DCD0, { 0xA0, 0x0C, 0x06, 0x7A, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x057037, { 0xE8, 0x34, 0xC4, 0xFF, 0xFF, 0x39, 0x1D, 0xD0, 0x27, 0x7A, 0x00, 0x74 } },
	{ 0x0C0A20, { 0xE8, 0xAB, 0x1D, 0xF9, 0xFF, 0x8D, 0x45, 0xE8, 0x50, 0x8D, 0x55, 0xD8 } },
	{ 0x0C0A77, { 0xE8, 0xC4, 0xFB, 0xFF, 0xFF, 0x85, 0xC0, 0x75, 0x0C, 0x83, 0xC6, 0x01 } },
	{ 0x055081, { 0xE8, 0x4A, 0xD7, 0xFF, 0xFF, 0x5F, 0x5B, 0x5E, 0x8B, 0xE5, 0x5D, 0xC3 } },
	{ 0x2281E0, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x74, 0x20, 0x83, 0x38 } },
	{ 0x102280, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF1, 0x85, 0xF6, 0x57, 0x8B, 0xFA, 0x74 } },
	{ 0x0B9A00, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18, 0x83, 0x3D, 0x5C, 0x54, 0x7C, 0x00 } },
	{ 0x0527D0, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x2C, 0x02, 0x00, 0x00, 0x83, 0x2D, 0x58 } },
	{ 0x062D00, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24, 0x56, 0x8B, 0xF1, 0xB9, 0x09, 0x00 } },
	{ 0x243C50, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x0C, 0x85, 0xC0, 0x7C, 0x20, 0x8B, 0x0D } },
	{ 0x04BEC0, { 0x33, 0xC0, 0x39, 0x05, 0x5C, 0x06, 0x7A, 0x00, 0x74, 0x05, 0xB8, 0x08 } },
	{ 0x0AA030, { 0x55, 0x8B, 0xEC, 0x51, 0x53, 0x57, 0x8B, 0xF9, 0x83, 0x3C, 0xBD, 0xC8 } },
	{ 0x04C2C0, { 0x83, 0x3D, 0x1C, 0x06, 0x7A, 0x00, 0x00, 0xC7, 0x05, 0xBC, 0xF2, 0x70 } },
	{ 0x068B7D, { 0xE9, 0xAE, 0x14, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068BB5, { 0xE9, 0x76, 0x14, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xE8 } },
	{ 0x068BE8, { 0xE9, 0x43, 0x14, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0x3B, 0x4E, 0xFE } },
	{ 0x068C18, { 0xE9, 0x13, 0x14, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0x0B, 0x4E, 0xFE } },
	{ 0x068C48, { 0xE9, 0xE3, 0x13, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0xDB, 0x4D, 0xFE } },
	{ 0x068C78, { 0xE9, 0xB3, 0x13, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0xAB, 0x4D, 0xFE } },
	{ 0x068CA8, { 0xE9, 0x83, 0x13, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0x7B, 0x4D, 0xFE } },
	{ 0x068CD8, { 0xE9, 0x53, 0x13, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0x4B, 0x4D, 0xFE } },
	{ 0x068D08, { 0xE9, 0x23, 0x13, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0x1B, 0x4D, 0xFE } },
	{ 0x068D38, { 0xE9, 0xF3, 0x12, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xE8, 0xEB, 0x4C, 0xFE } },
	{ 0x068D73, { 0xE9, 0xB8, 0x12, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068DB3, { 0xE9, 0x78, 0x12, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068DF3, { 0xE9, 0x38, 0x12, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068E33, { 0xE9, 0xF8, 0x11, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068E73, { 0xE9, 0xB8, 0x11, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068EB3, { 0xE9, 0x78, 0x11, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x068EF3, { 0xE9, 0x38, 0x11, 0x04, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC } },
	{ 0x211800, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x7C, 0x05, 0x83, 0xF8 } },
	{ 0x211830, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x85, 0xC0, 0x7C, 0x05, 0x83, 0xF8 } },
	{ 0x098146, { 0x39, 0x05, 0xDC, 0xEF, 0x7B, 0x00, 0xB9, 0x32, 0x00, 0x00, 0x00, 0x8D } },
	{ 0x09824E, { 0x83, 0x3D, 0xE0, 0xEF, 0x7B, 0x00, 0x00, 0x75, 0x2E, 0x8B, 0x0D, 0x6C } },
	{ 0x083616, { 0x68, 0x88, 0xCB, 0x7B, 0x00, 0x51, 0x56, 0xE8, 0xCE, 0x8B, 0x1D, 0x00 } },
	{ 0x057104, { 0xE8, 0x17, 0x10, 0x04, 0x00, 0x39, 0x1D, 0x14, 0x28, 0x7A, 0x00, 0x74 } },
	{ 0x06885A, { 0xA3, 0xB0, 0x6A, 0x7A, 0x00, 0x89, 0x0D, 0xAC, 0x6A, 0x7A, 0x00, 0xE8 } },
	{ 0x057E00, { 0xE8, 0xFB, 0xFC, 0xFF, 0xFF, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x04, 0x00 } },
	{ 0x0713EB, { 0xE8, 0x90, 0x50, 0x08, 0x00, 0x8B, 0x4D, 0xC0, 0x8B, 0x45, 0xD4, 0x0F } },
	{ 0x071308, { 0xE8, 0x43, 0x51, 0x08, 0x00, 0xE9, 0xDE, 0x00, 0x00, 0x00, 0x8B, 0x4D } },
	{ 0x07136C, { 0xE8, 0xDF, 0x50, 0x08, 0x00, 0xEB, 0x7D, 0x8B, 0x4D, 0x08, 0x8B, 0x55 } },
	{ 0x0F6450, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x20, 0x8B, 0x4D, 0x1C, 0x8B, 0x55, 0x18 } },
	{ 0x0DF185, { 0xE8, 0x96, 0x77, 0x01, 0x00, 0x85, 0xC0, 0x8B, 0x4D, 0xF8, 0x74, 0x07 } },
	{ 0x0DF3D1, { 0xE8, 0x4A, 0x75, 0x01, 0x00, 0x85, 0xC0, 0x8B, 0x4D, 0xF4, 0x74, 0x07 } },
	{ 0x0DF170, { 0xE8, 0xDB, 0x77, 0x01, 0x00, 0xEB, 0x13, 0x8B, 0x55, 0xEC, 0x52, 0x8D } },
	{ 0x0DF3BC, { 0xE8, 0x8F, 0x75, 0x01, 0x00, 0xEB, 0x13, 0x8B, 0x55, 0xE8, 0x52, 0x8D } },
	{ 0x0F6920, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x18, 0x8B, 0x4D, 0x14, 0x8B, 0x55, 0x10 } },
	{ 0x0F6950, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x1C, 0x8B, 0x4D, 0x18, 0x8B, 0x55, 0x14 } },
	{ 0x1FDEA0, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x8B, 0x56, 0x5C, 0x85, 0xD2 } },
	{ 0x1FDE89, { 0xFF, 0x15, 0x1C, 0xCB, 0x88, 0x00, 0xC7, 0x46, 0x54, 0x00, 0x00, 0x00 } },
	{ 0x2001F0, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x24, 0x02, 0x00, 0x00, 0xA1, 0xE0, 0x9D } },
	{ 0x2008D0, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0x83, 0x7D, 0x08, 0x00, 0xA1, 0xB4 } },
	{ 0x0F6480, { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x1C, 0x8B, 0x4D, 0x18, 0x8B, 0x55, 0x14 } },
	{ 0x1FDF37, { 0xE8, 0x84, 0xC5, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x5E, 0x5D } },
	{ 0x20A4C0, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x1F, 0x68, 0xC9 } },
	{ 0x116E46, { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0xF2, 0x8B, 0x55, 0x08, 0x8B, 0xCE, 0xE8 } },
	{ 0x116F85, { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x0C, 0x01, 0x00, 0x00, 0xA1, 0xE0, 0x9D } },
	{ 0x116E84, { 0x8B, 0xCA, 0x85, 0xC9, 0x75, 0x1C, 0x6A, 0x49, 0xE8, 0xFF, 0x11, 0xEF } },
	{ 0x098B3B, { 0xE8, 0x00, 0x97, 0x02, 0x00, 0x85, 0xC0, 0x0F, 0x85, 0xAC, 0x00, 0x00 } },
	{ 0x0878AE, { 0xE8, 0x8D, 0xA9, 0x03, 0x00, 0x85, 0xC0, 0x0F, 0x85, 0xBB, 0x00, 0x00 } },
};

constexpr uint32_t IMAGE_TIMESTAMP      = 0x574DDFBC;
constexpr uint32_t PEEK_MESSAGE_IMPORT  = 0x2CC480;  // where Game.exe keeps the address of PeekMessageA
constexpr uint32_t MAIN_LOOP_RETURN     = 0x051BD2;  // the call from the main loop, between two game steps
constexpr uint32_t DRAW_CALL            = 0x056FAA;  // a call made in each frame after the automap and before the panels
constexpr uint32_t DRAW_CALL_TARGET     = 0x055510;
constexpr uint32_t PANEL_DRAW_CALL        = 0x057037;  // a call made in each frame after the inventory
constexpr uint32_t PANEL_DRAW_CALL_TARGET = 0x053470;
constexpr uint32_t MENU_DRAW_CALL         = 0x057104;  // a call made in each frame after the panels, before the mouse pointer
constexpr uint32_t MENU_DRAW_CALL_TARGET  = 0x098120;
// The jumps to selectSkill, one for each key of a skill.
constexpr uint32_t SKILL_KEY_JUMPS[] = { 0x068B7D, 0x068BB5, 0x068BE8, 0x068C18, 0x068C48, 0x068C78, 0x068CA8, 0x068CD8, 0x068D08, 0x068D38, 0x068D73, 0x068DB3, 0x068DF3, 0x068E33, 0x068E73, 0x068EB3, 0x068EF3 };
constexpr uint32_t GROUND_NAME_CALL       = 0x0C0A20;  // the call of writeName for one label, while the player holds Alt
constexpr uint32_t GROUND_LABEL_CALL      = 0x0C0A77;  // the call that finds a free place for that label; 0 leaves the label out
constexpr uint32_t GROUND_LABEL_CALL_TARGET = 0x0C0640;
constexpr uint32_t HOVERED_NAME_CALL      = 0x055081;  // the call of writeName for the item under the mouse
constexpr uint32_t TILE_ICON_CALL         = 0x057E00;  // the call of addCell for the icon of a floor or wall tile
constexpr uint32_t PART_DRAW_CALL         = 0x0713EB;  // the call that draws one part of a unit, with the unit in esi
constexpr uint32_t PART_DRAW_CALL_TARGET  = 0x0F6480;
constexpr uint32_t WORLD_PART_DRAW_CALLS[]     = { 0x071308, 0x07136C };  // the same, with the perspective of the 3D renderers
constexpr uint32_t WORLD_PART_DRAW_CALL_TARGET = 0x0F6450;
constexpr uint32_t WALL_DRAW_CALLS[]       = { 0x0DF185, 0x0DF3D1 };  // the calls that draw a wall or tree, with its TilePlace in esi
constexpr uint32_t WALL_DRAW_CALL_TARGET   = 0x0F6920;
constexpr uint32_t FADED_WALL_DRAW_CALLS[] = { 0x0DF170, 0x0DF3BC };  // the same, for one that hides the player
constexpr uint32_t FADED_WALL_DRAW_CALL_TARGET = 0x0F6950;
constexpr uint32_t GET_PICTURE            = 0x2001F0;  // puts the picture in the request, and returns 0 if there is none
constexpr uint32_t PERSPECTIVE            = 0x32DA48;  // two numbers: the player wants it, and the renderer can do it
constexpr uint32_t TILE_LOADED_CALL       = 0x1FDF37;  // the call of finishTile, after the game reads a tile
// Two calls of isBusy, made just before the game uses an item. When it returns 1, the game does nothing.
constexpr uint32_t USE_FROM_BELT_CALL     = 0x098B3B;  // here ebx is not 0 when the item is for the mercenary
constexpr uint32_t USE_FROM_BACKPACK_CALL = 0x0878AE;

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
	at(api.mouseX, 0x3A6AB0);
	at(api.mouseY, 0x3A6AAC);
	return api;
}

inline auto LoadItemApi(uintptr_t base) -> ItemApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	ItemApi  api {};
	at(api.getCursorItem, 0x23C1E0);
	at(api.getFirstItem, 0x23B2C0);
	at(api.getNextItem, 0x23DFA0);
	at(api.getPage, 0x228250);
	at(api.getCode, 0x228590);
	at(api.getBeltItem, 0x23C7F0);
	at(api.findBeltSlot, 0x23C600);
	at(api.getMaxLife, 0x225D10);
	at(api.getMaxMana, 0x225D60);
	at(api.getStat, 0x225480);
	at(api.getDistance, 0x241530);
	at(api.isBlocked, 0x222B50);
	at(api.isBusy, 0x0C2240);
	at(api.sendId, 0x078680);
	at(api.sendUnit, 0x0786D0);
	at(api.panels, 0x3A27C0);
	at(api.sendIdAndSlot, 0x0786A0);
	at(api.sendIdAndPlace, 0x078700);
	at(api.getWornItem, 0x23BDE0);
	at(api.getBeltType, 0x221ED0);
	at(api.getBeltRow, 0x260CB0);
	at(api.getGoldLimit, 0x222E70);
	at(api.getAlignment, 0x2259B0);
	return api;
}

inline auto LoadHintApi(uintptr_t base) -> HintApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	HintApi    api {};
	at(api.getQuality, 0x227E70);
	at(api.getFlags, 0x2280A0);
	at(api.getType, 0x22B400);
	at(api.isType, 0x229BB0);
	at(api.getItemRow, 0x2335F0);
	at(api.getBodyPlaces, 0x22EA80);
	at(api.canWear, 0x22EAF0);
	at(api.getPrice, 0x22FDC0);
	at(api.getName, 0x08C060);
	at(api.box, 0x0F6300);
	at(api.difficulty, 0x3A060C);
	at(api.backpack, 0x3BCB88);
	return api;
}

inline auto LoadLootApi(uintptr_t base) -> LootApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	LootApi    api {};
	at(api.getItemLevel, 0x2281E0);
	at(api.writeName, 0x0527D0);
	at(api.drawLabel, 0x102280);
	at(api.playSound, 0x0B9A00);
	at(api.labelX, 0x30F854);
	at(api.labelY, 0x30F858);
	return api;
}

inline auto LoadSkillApi(uintptr_t base) -> SkillApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	SkillApi   api {};
	at(api.selectSkill, 0x0AA030);
	at(api.clickWorld, 0x062D00);
	at(api.getClickKeys, 0x04BEC0);
	at(api.setRightSkill, 0x243C50);
	at(api.sendIdAndSlot, 0x0786A0);
	at(api.lastSlot, 0x3C0708);
	at(api.isLeftSkill, 0x3C07B8);
	at(api.leftHeld, 0x3A0658);
	at(api.rightHeld, 0x3A0654);
	at(api.released, 0x3A0670);
	at(api.waiting, 0x3A6A98);
	at(api.lastButton, 0x30F2BC);
	at(api.openPanels, 0x3A5210);
	at(api.chatOn, 0x3A0620);
	at(api.keys, 0x3A6F90);
	return api;
}

inline auto LoadStatusApi(uintptr_t base) -> StatusApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	StatusApi  api {};
	at(api.getExperience, 0x211800);
	at(api.getMaxLevel, 0x211830);
	at(api.lifeNumbers, 0x3BEFDC);
	at(api.manaNumbers, 0x3BEFE0);
	return api;
}

inline auto LoadTileApi(uintptr_t base) -> TileApi {
	const auto at = [base]<typename T>(T& target, uint32_t offset) { target = reinterpret_cast<T>(base + offset); };
	TileApi    api {};
	at(api.finishTile, 0x20A4C0);
	at(api.openFile, 0x116E46);
	at(api.readFile, 0x116F85);
	at(api.closeFile, 0x116E84);
	at(api.tileSets, 0x4ADBB4);
	at(api.releaseTextures, 0x48CB1C);
	return api;
}

}
