#pragma once
#ifndef ATN_NET_PACKET_H
#define ATN_NET_PACKET_H

namespace atn {
namespace net {

// Object of 4 bytes that is set to 0 by the constructor of every packet (0x8087F5FC). Nothing reads it in the code seen
// so far. The names in this file are descriptive.
struct PacketShared {
    ~PacketShared() {}  // 0x804D818C

    static PacketShared& GetInstance() {
        static PacketShared sInstance;
        return sInstance;
    }

    int mUnk00;  // only cleared
};

struct PacketHeader {
    PacketHeader(unsigned short id) : mSize(sizeof(unsigned short)), mId(id) {}

    unsigned short mSize;  // +0x00: with the number
    unsigned short mId;    // +0x02: see the MP::func_* classes
};

// One message with its data. 0x804D8118 and 0x804D81D4 are constructors.
template <typename T>
struct Packet : PacketHeader {
    // Clears the contents: not all senders set everything, and the rest of the stack is not for the others.
    Packet(unsigned short id = 0) : PacketHeader(id), mData() {
        PacketShared::GetInstance().mUnk00 = 0;
        mSize = sizeof(T) + sizeof(unsigned short);
    }

    T* GetData() { return &mData; }

    T mData;  // +0x04
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_PACKET_H
