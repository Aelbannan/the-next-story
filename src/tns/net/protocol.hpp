#pragma once

// The packets of the native multiplayer. Everything is big-endian, as in the messages of the game that they carry
// (atn/net/WireFormat.h).
//
// A packet starts with MAGIC, VERSION and its Type. The host of a room relays between its guests, so that only it has
// to be reachable, and gives every guest a secret number (`token`) that all packets of the connection have.
//
// Nothing here trusts what arrives: decode() only accepts packets that are complete, have nothing behind their end and
// only have values that make sense.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tns {
namespace net {

constexpr uint32_t MAGIC = 0x544E4D50; // "TNMP"
// Raise it when a packet or the messages of the game change: other versions are ignored.
// 2: big-endian numbers, also in the messages of the game.
constexpr uint8_t VERSION = 2;

constexpr uint8_t MAX_MEMBERS = 6; // consoles in a room, with the host
constexpr uint8_t NO_AID = 0xFF;

// Below the 1252 bytes that fit through the VPNs with the smallest packets
constexpr size_t MAX_PACKET_SIZE = 1200;
constexpr size_t MAX_MESSAGE_SIZE = 1152; // of the game, which sends up to 1024
constexpr size_t MAX_NAME_LENGTH = 15;
constexpr size_t MAX_MATCH_KEYS = 8;
constexpr size_t USER_DATA_SIZE = 4;
// Of a Query and a Join. Not smaller than their answers: nobody can use a host to flood somebody else.
constexpr size_t REQUEST_SIZE = 160;

enum class Type : uint8_t {
    Query = 1,  // who has a room?
    Advert,     // this room is here
    Join,       // a guest asks to enter
    Challenge,  // the guest has to repeat the Join with this number, so its address is real
    Accept,     // it may enter
    Reject,     // it may not
    Reliable,   // a message that arrives once and in its order
    Unreliable, // a message that may get lost
    Ack,        // nothing but the header of a connection
    Disconnect, // the end of the connection
};

enum class RejectReason : uint8_t { Refused = 1, Full, Closed, NoRoom };

// What the messages of a connection are.
enum class Kind : uint8_t {
    User = 1,     // of the game
    MemberJoined, // of the host: `source` is there
    MemberLeft,   // of the host: `source` is gone
    Ping,         // the 4 bytes come back in a Pong
    Pong,
};

struct MatchKey {
    uint32_t name = 0; // see hashKey
    int32_t value = 0;
};

uint32_t hashKey(const char* name);

struct RoomInfo {
    uint64_t id = 0; // a random number
    bool isForAnybody = false; // of "worldwide", else a room of a friend
    bool isOpen = false;
    uint8_t status = 0; // FRIEND_STATUS_ and the mode of MP::Manager2, 0 to 9
    uint8_t mode = 0;
    uint8_t members = 1;
    uint8_t maxMembers = MAX_MEMBERS;
    std::u16string name; // of the host
    std::vector<MatchKey> keys;
};

struct Frame {
    Kind kind = Kind::User;
    uint8_t source = NO_AID;
    uint8_t target = NO_AID;
    std::vector<uint8_t> data;
};

// One packet. Only the fields of its type count.
struct Packet {
    Type type = Type::Query;

    uint64_t nonce = 0;  // all without a connection: the answer has that of the request
    uint64_t sender = 0; // Query: the room that the sender has itself, or 0
    RoomInfo room;       // Advert
    uint64_t roomId = 0; // Join
    uint64_t cookie = 0; // Join, Challenge
    uint8_t userData[USER_DATA_SIZE] = {}; // Join
    uint8_t aid = NO_AID;     // Accept
    uint8_t hostAid = NO_AID; // Accept
    uint8_t memberMask = 0;   // Accept: who is there already, a bit for each
    RejectReason reason = RejectReason::Refused; // Reject

    uint64_t token = 0;    // Accept, and all of a connection
    uint32_t ack = 0;      // those of a connection: the first Reliable that is missing
    uint32_t ackBits = 0;  // and which of the 32 behind it have arrived
    uint32_t sequence = 0; // Reliable
    Frame frame;           // Reliable, Unreliable
};

// Empty if a field has no value that decode() accepts.
std::vector<uint8_t> encode(const Packet& packet);
bool decode(const uint8_t* data, size_t size, Packet& packet);

} // namespace net
} // namespace tns
