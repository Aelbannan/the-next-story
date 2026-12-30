// See protocol.hpp.

#include "protocol.hpp"

#include <utility>

namespace tns {
namespace net {
namespace {

class Writer {
public:
    void u8(uint8_t value) { mData.push_back(value); }
    void u16(uint16_t value) { write(value, 2); }
    void u32(uint32_t value) { write(value, 4); }
    void u64(uint64_t value) { write(value, 8); }
    void bytes(const uint8_t* data, size_t size) { mData.insert(mData.end(), data, data + size); }
    void padTo(size_t size) {
        if (mData.size() < size) {
            mData.resize(size, 0);
        }
    }
    std::vector<uint8_t> take() { return std::move(mData); }
    size_t size() const { return mData.size(); }

private:
    void write(uint64_t value, int count) {
        for (int i = 0; i < count; i++) {
            mData.push_back(static_cast<uint8_t>(value >> (8 * i)));
        }
    }

    std::vector<uint8_t> mData;
};

// Gives zeros behind the end, and remembers that.
class Reader {
public:
    Reader(const uint8_t* data, size_t size) : mData(data), mSize(size) {}

    uint8_t u8() { return static_cast<uint8_t>(read(1)); }
    uint16_t u16() { return static_cast<uint16_t>(read(2)); }
    uint32_t u32() { return static_cast<uint32_t>(read(4)); }
    uint64_t u64() { return read(8); }
    bool bytes(uint8_t* out, size_t size) {
        if (!has(size)) {
            return false;
        }
        for (size_t i = 0; i < size; i++) {
            out[i] = mData[mPos++];
        }
        return true;
    }
    size_t rest() const { return mSize - mPos; }
    bool isValid() const { return mIsValid; }
    bool isAtEnd() const { return mIsValid && mPos == mSize; }
    // Only zeros up to the end, which is at `size`
    bool isPaddedTo(size_t size) {
        if (!mIsValid || mSize != size) {
            return false;
        }
        while (mPos < mSize) {
            if (mData[mPos++] != 0) {
                return false;
            }
        }
        return true;
    }

private:
    bool has(size_t size) {
        if (!mIsValid || mSize - mPos < size) {
            mIsValid = false;
        }
        return mIsValid;
    }
    uint64_t read(int count) {
        if (!has(static_cast<size_t>(count))) {
            return 0;
        }
        uint64_t value = 0;
        for (int i = 0; i < count; i++) {
            value |= static_cast<uint64_t>(mData[mPos++]) << (8 * i);
        }
        return value;
    }

    const uint8_t* mData;
    size_t mSize;
    size_t mPos = 0;
    bool mIsValid = true;
};

bool isMember(uint8_t aid) { return aid < MAX_MEMBERS; }

// Control characters would break the lines of the menu
bool isPrintable(char16_t c) { return c >= 0x20 && c != 0x7F; }

bool isValid(const RoomInfo& room) {
    if (room.id == 0 || room.status > 9 || room.mode > 9 || room.members < 1 || room.members > room.maxMembers ||
        room.maxMembers > MAX_MEMBERS || room.name.size() > MAX_NAME_LENGTH || room.keys.size() > MAX_MATCH_KEYS) {
        return false;
    }
    for (const char16_t c : room.name) {
        if (!isPrintable(c)) {
            return false;
        }
    }
    return true;
}

bool isValid(const Frame& frame) {
    if (!isMember(frame.source) || !isMember(frame.target)) {
        return false;
    }
    switch (frame.kind) {
    case Kind::User:
        return !frame.data.empty() && frame.data.size() <= MAX_MESSAGE_SIZE && frame.source != frame.target;
    case Kind::MemberJoined:
    case Kind::MemberLeft:
        return frame.data.empty();
    case Kind::Ping:
    case Kind::Pong:
        return frame.data.size() == 4 && frame.source != frame.target;
    }
    return false;
}

bool isValid(const Packet& packet) {
    switch (packet.type) {
    case Type::Query:
        return true;
    case Type::Advert:
        return isValid(packet.room);
    case Type::Join:
        return packet.roomId != 0;
    case Type::Challenge:
        return packet.cookie != 0;
    case Type::Accept:
        return packet.token != 0 && isMember(packet.aid) && isMember(packet.hostAid) && packet.aid != packet.hostAid &&
               packet.memberMask < 1 << MAX_MEMBERS && (packet.memberMask >> packet.hostAid & 1) != 0 &&
               (packet.memberMask >> packet.aid & 1) == 0;
    case Type::Reject:
        return packet.reason >= RejectReason::Refused && packet.reason <= RejectReason::NoRoom;
    case Type::Reliable:
        return packet.token != 0 && isValid(packet.frame);
    case Type::Unreliable:
        // Members have to come and go in the right order
        return packet.token != 0 && isValid(packet.frame) && packet.frame.kind != Kind::MemberJoined &&
               packet.frame.kind != Kind::MemberLeft;
    case Type::Ack:
    case Type::Disconnect:
        return packet.token != 0;
    }
    return false;
}

void writeRoom(Writer& out, const RoomInfo& room) {
    out.u64(room.id);
    out.u8(static_cast<uint8_t>((room.isForAnybody ? 1 : 0) | (room.isOpen ? 2 : 0)));
    out.u8(room.status);
    out.u8(room.mode);
    out.u8(room.members);
    out.u8(room.maxMembers);
    out.u8(static_cast<uint8_t>(room.name.size()));
    for (const char16_t c : room.name) {
        out.u16(static_cast<uint16_t>(c));
    }
    out.u8(static_cast<uint8_t>(room.keys.size()));
    for (const MatchKey& key : room.keys) {
        out.u32(key.name);
        out.u32(static_cast<uint32_t>(key.value));
    }
}

bool readRoom(Reader& in, RoomInfo& room) {
    room.id = in.u64();
    const uint8_t flags = in.u8();
    room.isForAnybody = (flags & 1) != 0;
    room.isOpen = (flags & 2) != 0;
    room.status = in.u8();
    room.mode = in.u8();
    room.members = in.u8();
    room.maxMembers = in.u8();
    const size_t length = in.u8();
    if (!in.isValid() || flags > 3 || length > MAX_NAME_LENGTH) {
        return false;
    }
    room.name.clear();
    for (size_t i = 0; i < length; i++) {
        room.name.push_back(static_cast<char16_t>(in.u16()));
    }
    const size_t keys = in.u8();
    if (!in.isValid() || keys > MAX_MATCH_KEYS) {
        return false;
    }
    room.keys.clear();
    for (size_t i = 0; i < keys; i++) {
        MatchKey key;
        key.name = in.u32();
        key.value = static_cast<int32_t>(in.u32());
        room.keys.push_back(key);
    }
    return in.isValid();
}

} // namespace

uint32_t hashKey(const char* name) {
    uint32_t hash = 0x811C9DC5; // FNV-1a
    for (; *name != '\0'; name++) {
        hash = (hash ^ static_cast<uint8_t>(*name)) * 0x01000193;
    }
    return hash;
}

std::vector<uint8_t> encode(const Packet& packet) {
    if (!isValid(packet)) {
        return {};
    }
    Writer out;
    out.u32(MAGIC);
    out.u8(VERSION);
    out.u8(static_cast<uint8_t>(packet.type));
    switch (packet.type) {
    case Type::Query:
        out.u64(packet.nonce);
        out.u64(packet.sender);
        out.padTo(REQUEST_SIZE);
        break;
    case Type::Advert:
        out.u64(packet.nonce);
        writeRoom(out, packet.room);
        break;
    case Type::Join:
        out.u64(packet.nonce);
        out.u64(packet.roomId);
        out.u64(packet.cookie);
        out.bytes(packet.userData, USER_DATA_SIZE);
        out.padTo(REQUEST_SIZE);
        break;
    case Type::Challenge:
        out.u64(packet.nonce);
        out.u64(packet.cookie);
        break;
    case Type::Accept:
        out.u64(packet.nonce);
        out.u64(packet.token);
        out.u8(packet.aid);
        out.u8(packet.hostAid);
        out.u8(packet.memberMask);
        break;
    case Type::Reject:
        out.u64(packet.nonce);
        out.u8(static_cast<uint8_t>(packet.reason));
        break;
    case Type::Reliable:
    case Type::Unreliable:
    case Type::Ack:
    case Type::Disconnect:
        out.u64(packet.token);
        out.u32(packet.ack);
        out.u32(packet.ackBits);
        if (packet.type == Type::Reliable) {
            out.u32(packet.sequence);
        }
        if (packet.type == Type::Reliable || packet.type == Type::Unreliable) {
            out.u8(static_cast<uint8_t>(packet.frame.kind));
            out.u8(packet.frame.source);
            out.u8(packet.frame.target);
            out.bytes(packet.frame.data.data(), packet.frame.data.size());
        }
        break;
    }
    return out.take();
}

bool decode(const uint8_t* data, size_t size, Packet& packet) {
    if (size > MAX_PACKET_SIZE) {
        return false;
    }
    Reader in(data, size);
    if (in.u32() != MAGIC || in.u8() != VERSION) {
        return false;
    }
    packet = Packet();
    packet.type = static_cast<Type>(in.u8());
    if (!in.isValid()) {
        return false;
    }
    bool isComplete = false;
    switch (packet.type) {
    case Type::Query:
        packet.nonce = in.u64();
        packet.sender = in.u64();
        isComplete = in.isPaddedTo(REQUEST_SIZE);
        break;
    case Type::Advert:
        packet.nonce = in.u64();
        isComplete = readRoom(in, packet.room) && in.isAtEnd();
        break;
    case Type::Join:
        packet.nonce = in.u64();
        packet.roomId = in.u64();
        packet.cookie = in.u64();
        in.bytes(packet.userData, USER_DATA_SIZE);
        isComplete = in.isPaddedTo(REQUEST_SIZE);
        break;
    case Type::Challenge:
        packet.nonce = in.u64();
        packet.cookie = in.u64();
        isComplete = in.isAtEnd();
        break;
    case Type::Accept:
        packet.nonce = in.u64();
        packet.token = in.u64();
        packet.aid = in.u8();
        packet.hostAid = in.u8();
        packet.memberMask = in.u8();
        isComplete = in.isAtEnd();
        break;
    case Type::Reject:
        packet.nonce = in.u64();
        packet.reason = static_cast<RejectReason>(in.u8());
        isComplete = in.isAtEnd();
        break;
    case Type::Reliable:
    case Type::Unreliable:
    case Type::Ack:
    case Type::Disconnect:
        packet.token = in.u64();
        packet.ack = in.u32();
        packet.ackBits = in.u32();
        if (packet.type == Type::Reliable) {
            packet.sequence = in.u32();
        }
        if (packet.type == Type::Reliable || packet.type == Type::Unreliable) {
            packet.frame.kind = static_cast<Kind>(in.u8());
            packet.frame.source = in.u8();
            packet.frame.target = in.u8();
            if (!in.isValid() || in.rest() > MAX_MESSAGE_SIZE) {
                return false;
            }
            packet.frame.data.resize(in.rest());
            in.bytes(packet.frame.data.data(), packet.frame.data.size());
        }
        isComplete = in.isAtEnd();
        break;
    default:
        return false;
    }
    return isComplete && isValid(packet);
}

} // namespace net
} // namespace tns
