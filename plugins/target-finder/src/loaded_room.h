#pragma once
#include "game.h"

namespace target_finder {

// Keeps a room loaded while this object exists.
class LoadedRoom {
public:
	LoadedRoom(const d2::Api& game, d2::Room2& room) : m_game(game), m_room(room), m_mine(room.room1 == nullptr) {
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
