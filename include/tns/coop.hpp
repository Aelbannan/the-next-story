#pragma once

// The setting "coop": two players in the story on one screen. The first player goes on as ever. The second one plays
// an ally, whom the computer plays otherwise. The game itself has a single player everywhere: its camera, its pad, its
// displays and the first character of PlayerManager. CoopPlayers (CoopPlayers.h) exchanges them while it is the turn
// of the second player, and atn::RenderManager draws one picture for each of the two.
//
// This file has what needs no game, for the unit test too.

#include "config.hpp"

namespace tns {
namespace coop {

// Of a picture, from 0 to 1
struct Area {
    float x, y, width, height;
};

// Where the picture of a player belongs. Player 0 is the first one.
constexpr Area getArea(config::Coop split, int player) {
    switch (split) {
    case config::Coop::LeftRight:
        return {player == 0 ? 0.0f : 0.5f, 0.0f, 0.5f, 1.0f};
    case config::Coop::TopBottom:
        return {0.0f, player == 0 ? 0.0f : 0.5f, 1.0f, 0.5f};
    case config::Coop::Off:
        break;
    }
    return {0.0f, 0.0f, 1.0f, 1.0f};
}

// The next one after `current` that somebody can play, once around the party. Never the one that the other player has
// (-1: none), and `current` itself if there is nobody else. With current -1 the first one, or -1.
// `canPlay(index)` tells about each member.
template <typename Function>
int findNextMember(int count, int current, int other, const Function& canPlay) {
    for (int i = 1; i <= count; i++) {
        const int index = (current + i) % count;
        if (index != other && index != current && canPlay(index)) {
            return index;
        }
    }
    return current;
}

// Brings the second player back who stays behind. In units of the game, 10 cm.
class Leash {
public:
    static constexpr float LIMIT = 500.0f; // farther away for a while
    static constexpr float FAR_LIMIT = 1000.0f; // at once
    static constexpr int PATIENCE = 90; // updates, 3 seconds

    // Once per update. True: put them next to the first player now.
    bool update(float distance) {
        mFrames = distance > LIMIT ? mFrames + 1 : 0;
        if (mFrames < PATIENCE && !(distance > FAR_LIMIT)) {
            return false;
        }
        mFrames = 0;
        return true;
    }
    void reset() { mFrames = 0; }

private:
    int mFrames = 0;
};

} // namespace coop
} // namespace tns
