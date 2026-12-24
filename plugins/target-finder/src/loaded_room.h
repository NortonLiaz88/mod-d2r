#pragma once
#include "game.h"

namespace target_finder {

// Keeps a room loaded while this object exists. A room can be loaded without being held: the game frees it as soon as a
// room next to it is removed. So this class looks at the count of holders, not at whether the room is loaded.
class LoadedRoom {
public:
	LoadedRoom(const d2::Api& game, d2::Room2& room) : m_game(game), m_room(room), m_mine(room.loads == 0) {
		if (m_mine) game.addRoom(*game.act, room.level->number, room.x, room.y, nullptr);
	}
	~LoadedRoom() {
		if (m_mine) m_game.removeRoom(*m_game.act, m_room.level->number, m_room.x, m_room.y, nullptr);
	}
	LoadedRoom(const LoadedRoom&)                    = delete;
	auto operator=(const LoadedRoom&) -> LoadedRoom& = delete;

private:
	const d2::Api& m_game;
	d2::Room2&     m_room;
	bool           m_mine;
};

}
