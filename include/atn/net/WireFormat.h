#pragma once
#ifndef ATN_NET_WIREFORMAT_H
#define ATN_NET_WIREFORMAT_H

namespace atn {
namespace net {

// The layout of a message between consoles. All of them send what the Wii has in its memory: big-endian numbers, and
// bit fields that begin at the highest bit. The structures of the hosts of the port have the same members at the same
// places, but little-endian numbers, and their bit fields begin at the lowest bit.
//
// A layout is a text with an entry for each member or array, in order and with the padding:
//   b8          8 bytes that stay as they are
//   h4, w3      4 numbers with 16 bits, 3 with 32 bits (also float)
//   {1,1,6}     an 8-bit unit with fields of 1, 1 and 6 bits; 16 or 32 bits if their sum is that. Name all bits.
//
// The number of bytes that a layout describes, -1 if it is malformed.
int GetWireSize(const char* layout);

// Copies a structure to its form on the wire, and back. The addresses may be the same, and need no alignment.
void ToWire(const char* layout, void* wire, const void* host);
void FromWire(const char* layout, void* host, const void* wire);

}  // namespace net
}  // namespace atn

// The bit fields of MP::PlayerFlags and of atn::net::Manager::Player.
#define WIRE_PLAYER_FLAGS "{1,1,1,1,1,1,4,8,1,1,2,4,4,1,1}"
#define WIRE_NET_PLAYER_FLAGS "{1,1,1,1,1,27}"
// Parts of the messages of MP::Manager2, with the names of the structures there.
#define WIRE_CHARA_PACKET "w1 h4 w1 b2 {1,1,1,1,1,1,1,1} {1,1,1,1,1,1,1,1}"
#define WIRE_CHARA_DATA WIRE_CHARA_PACKET " b1"
#define WIRE_STATUS_DATA "w1 h1 b2 {1,1,1,1,4} b1"
#define WIRE_MOVE_DATA "w6 h6 w2"
#define WIRE_MOTION_PACKET "h2 b3 {1,7} b1"
#define WIRE_BULLET_DATA "w9 b2"
#define WIRE_PLAYER_STATE_DATA "w7 " WIRE_PLAYER_FLAGS
#define WIRE_LOBBY_DATA "w2 b1 w7 " WIRE_PLAYER_FLAGS " b25 w8 h2 b7"

#endif  // ATN_NET_WIREFORMAT_H
