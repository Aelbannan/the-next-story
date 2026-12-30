#pragma once

// What the multiplayer does at the moment, for the settings window and the test interface.
// Only needs the standard library. For any thread.

#include <cstdint>
#include <string>

namespace tns {
namespace net {

struct NetStatus {
    enum class State {
        Off,       // the game has not logged in, or the multiplayer is off: there are no sockets
        LoggedIn,  // the game looks for rooms
        Searching, // for anybody
        Joining,
        Hosting,
        Connected, // to the room of somebody else
        Online,    // uses a server for Nintendo WFC. The game does not tell more.
    };

    State state = State::Off;
    int members = 0; // of the room, with this console
    int rooms = 0;   // that were found
    int roundTrip = 0; // milliseconds
    uint64_t sent = 0; // packets
    uint64_t received = 0;
    uint64_t rejected = 0;
    uint64_t resent = 0;
    int sockets = 0; // only while Online
    std::string error; // the last one, in English. Empty: none
};

NetStatus getStatus();
const char* getStateName(NetStatus::State state);

// Leaves the room and closes all sockets, before the process ends.
void shutdown();

} // namespace net
} // namespace tns
