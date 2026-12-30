// What the multiplayer sends to other consoles has the form that it has on the Wii (atn/net/WireFormat.h): every number
// is big-endian, and bit fields begin at the highest bit.

#include "test.hpp"

#include "../src/tns/net/protocol.hpp"

#include "MP/ManagerMP.h"
#include "MP/PacketPackMP.h"
#include "MP/func_client_update.h"
#include "MP/func_player_info_status.h"
#include "atn/net/Packet.h"
#include "atn/net/WireFormat.h"

#include "revoex/net_aes.h"

#include <revolution/os/OSCrc.h>
#include <tns/endian.hpp>
#include <tns/endian_c.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

extern "C" void MATH_CalcSHA1(u32* digest, const u8* data, int length);

namespace {

using Bytes = std::vector<uint8_t>;

template <typename T>
Bytes toBytes(const T& value) {
    Bytes bytes(sizeof(T));
    std::memcpy(bytes.data(), &value, sizeof(T));
    return bytes;
}

// A second reading of the layouts, only for what the test needs: the size of the unit that each byte belongs to, and 0
// for bit fields.
std::vector<int> getUnits(const std::string& layout) {
    std::vector<int> units;
    size_t at = 0;
    while (at < layout.size()) {
        size_t end = layout.find(' ', at);
        end = end == std::string::npos ? layout.size() : end;
        const std::string entry = layout.substr(at, end - at);
        at = end + 1;
        if (entry[0] == '{') {
            int bits = 0;
            for (size_t i = 1; i < entry.size(); i = entry.find_first_of(",}", i) + 1) {
                bits += std::stoi(entry.substr(i));
            }
            units.insert(units.end(), bits / 8, 0);
            continue;
        }
        const int size = entry[0] == 'w' ? 4 : entry[0] == 'h' ? 2 : 1;
        units.insert(units.end(), std::stoi(entry.substr(1)) * size, size);
    }
    return units;
}

void testLayouts() {
    using namespace atn::net;
    CHECK(GetWireSize("") == 0 && GetWireSize("b3 h2 w1 {1,7} {4,12} {1,1,30}") == 18);
    for (const char* bad : {"x1", "b", "b0", "w-1", "{1,2}", "{1,7", "{}", "{8,}", "h2,"}) {
        CHECK(GetWireSize(bad) == -1);
    }
    const u32 word = 0x01020304;
    unsigned char wire[4];
    ToWire("w1", wire, &word);
    CHECK(std::memcmp(wire, "\x01\x02\x03\x04", 4) == 0);
    const u16 halves[2] = {0x0102, 0x0304};
    ToWire("h2", wire, halves);
    CHECK(std::memcmp(wire, "\x01\x02\x03\x04", 4) == 0);
    const float one = 1.0f;
    ToWire("w1", wire, &one);
    CHECK(std::memcmp(wire, "\x3F\x80\x00\x00", 4) == 0);
    // The first field is the lowest bit here and the highest bit there
    const u8 bits = 0x01 | 0x15 << 1;
    ToWire("{1,7}", wire, &bits);
    CHECK(wire[0] == (0x80 | 0x15));
}

void testHeader() {
    atn::net::Packet<u32> packet(0x1016);
    CHECK(toBytes(static_cast<const atn::net::PacketHeader&>(packet)) == Bytes({0x00, 0x06, 0x10, 0x16}));
    CHECK(packet.mSize == 6 && packet.mId == 0x1016);
    atn::net::FuncMessageRecord record = {};
    record.mId = 0x29;
    record.mSequence = 0x1234;
    CHECK(toBytes(record) == Bytes({0x29, 0x00, 0x12, 0x34}));
}

// Every class func_*
void testMessages() {
    atn::net::PacketPack* pack = MP::ManagerMP::Instance()->GetPacketPack();
    int count = 0;
    for (int index = 1; index < MP::FUNC_MESSAGE_COUNT; index++) {
        atn::net::FuncMessage* message = pack->GetMessage(static_cast<unsigned char>(index));
        CHECK(message != nullptr && message->GetMessageIndex() == index);
        if (message == nullptr) {
            continue;
        }
        count++;
        const int size = message->GetPayloadSize();
        const std::vector<int> units = getUnits(message->GetWireLayout());
        // A class without members has 1 byte, which stays 0
        const bool isEmpty = units.empty();
        const bool isSizeRight = isEmpty ? size <= 1 : atn::net::GetWireSize(message->GetWireLayout()) == size;
        if (!isSizeRight || (!isEmpty && static_cast<int>(units.size()) != size)) {
            std::printf("message %d: payload %d, layout %d\n", index, size, static_cast<int>(units.size()));
        }
        CHECK(isSizeRight);
        // These two have another structure in the memory of the host
        if (isEmpty || index == MP::FUNC_CLIENT_UPDATE || index == MP::FUNC_PLAYER_INFO_STATUS) {
            continue;
        }
        alignas(8) uint8_t host[512];
        alignas(8) uint8_t wire[512] = {};
        alignas(8) uint8_t copy[512] = {};
        for (int i = 0; i < size; i++) {
            host[i] = static_cast<uint8_t>(i * 37 + index * 11 + 1);
        }
        message->Serialize(reinterpret_cast<atn::net::FuncMessagePayload*>(wire),
                           reinterpret_cast<const atn::net::FuncMessagePayload*>(host));
        bool isRight = true;
        for (int first = 0; first < size;) {
            const int unit = units[first];
            for (int i = 0; i < unit; i++) {
                isRight = isRight && wire[first + i] == host[first + unit - 1 - i];
            }
            first += unit != 0 ? unit : 1;
        }
        if (!isRight) {
            std::printf("message %d is not big-endian\n", index);
        }
        CHECK(isRight);
        char* cursor = reinterpret_cast<char*>(wire);
        CHECK(message->Deserialize(reinterpret_cast<atn::net::FuncMessagePayload*>(copy), sizeof(copy), &cursor, 1) ==
              size);
        CHECK(cursor == reinterpret_cast<char*>(wire) + size && std::memcmp(copy, host, size) == 0);
    }
    CHECK(count == MP::FUNC_MESSAGE_COUNT - 1);
}

void testPlayer() {
    atn::net::Manager::Player player = atn::net::Manager::Player();
    player.mId = 3;
    player.mProfile = 0x01020304;
    player.mLatency = 0x05060708;
    player.mExp = 0x0A0B0C0D;
    wcscpy(player.mName, L"Za\x00EBl");
    uint8_t data[52];
    MP::func_client_update().Serialize(reinterpret_cast<atn::net::FuncMessagePayload*>(data), &player);
    CHECK(std::memcmp(data, "\x03\0\0\0\x01\x02\x03\x04\x05\x06\x07\x08", 12) == 0);
    CHECK(std::memcmp(data + 16, "\0Z\0a\0\xEB\0l\0\0", 10) == 0);
    CHECK(std::memcmp(data + 48, "\x0A\x0B\x0C\x0D", 4) == 0);
}

// The bytes as a Wii sends them. They begin at an odd address, as they may in a packet.
void testReceivedPlayer() {
    MP::func_client_update message;
    Bytes data = {0xFF, 0x05, 0,    0,    0,    0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x80, 0,   0, 0,
                  0,    'Z',  0,    0xEB, 0x30, 0x42};
    data.resize(1 + 48, 0);
    data.insert(data.end(), {0x99, 0xAA, 0xBB, 0xCC});
    CHECK(static_cast<int>(data.size()) == 1 + message.GetPayloadSize());
    char* const begin = reinterpret_cast<char*>(data.data()) + 1;
    char* cursor = begin;
    atn::net::Manager::Player player = atn::net::Manager::Player();
    CHECK(message.Deserialize(&player, sizeof(player), &cursor, 1) == 52 && cursor == begin + 52);
    CHECK(static_cast<u8>(player.mId) == 5);
    CHECK(static_cast<u32>(player.mProfile) == 0x11223344 && static_cast<u32>(player.mLatency) == 0x55667788);
    // The first flag is the highest bit there and the lowest one here
    CHECK(toBytes(player.mFlags) == Bytes({1, 0, 0, 0}));
    CHECK(player.mName[0] == L'Z' && player.mName[1] == 0xEB && player.mName[2] == 0x3042 && player.mName[3] == 0);
    CHECK(static_cast<u32>(player.mExp) == 0x99AABBCC);

    // The mode 0 only goes behind it. A name that fills its place still gets an end.
    cursor = begin;
    CHECK(message.Deserialize(nullptr, 0, &cursor, 0) == 52 && cursor == begin + 52);
    std::memset(begin + 16, 0x41, 32);
    cursor = begin;
    message.Deserialize(&player, sizeof(player), &cursor, 1);
    CHECK(player.mName[14] == 0x4141 && player.mName[15] == 0);
}

void testPlayerInfoStatus() {
    MP::func_player_info_status message;
    CHECK(message.GetPayloadSize() == 60);
    // 15 numbers: 0x01020300, 0x01020301, ...
    Bytes wire = {0xFF};
    for (uint8_t i = 0; i < 15; i++) {
        wire.insert(wire.end(), {1, 2, 3, i});
    }
    char* const begin = reinterpret_cast<char*>(wire.data()) + 1;
    char* cursor = begin;
    MP::PlayerInfoStatus info;
    std::memset(&info, 0xCD, sizeof(info));
    CHECK(message.Deserialize(&info, sizeof(info), &cursor, 1) == 60 && cursor == begin + 60);
    CHECK(info.mField00 == 0x01020300 && info.mField04 == 0x01020301 && info.mField20 == 0x01020308);
    u32 words[8];
    std::memcpy(words, info.mField44, 16);
    CHECK(words[0] == 0x01020309 && words[3] == 0x0102030C);
    std::memcpy(words, info.mField54, 8);
    CHECK(words[0] == 0x0102030D && words[1] == 0x0102030E);
    // The blocks that are not sent are empty
    CHECK(Bytes(info.mField24, info.mField24 + 0x20) == Bytes(0x20) && Bytes(info.mField5C, info.mField5C + 0x20) == Bytes(0x20));

    std::memset(info.mField24, 0xEE, sizeof(info.mField24));
    alignas(8) uint8_t sent[60] = {};
    message.Serialize(reinterpret_cast<atn::net::FuncMessagePayload*>(sent), &info);
    CHECK(Bytes(sent, sent + 60) == Bytes(wire.begin() + 1, wire.end()));
}

Bytes fromHex(const std::string& text) {
    Bytes bytes;
    for (size_t i = 0; i < text.size(); i += 2) {
        bytes.push_back(static_cast<uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
    }
    return bytes;
}

// Published values: NIST SP 800-38A F.2.5 and FIPS 180
void testAlgorithms() {
    const Bytes key = fromHex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4");
    const Bytes iv = fromHex("000102030405060708090a0b0c0d0e0f");
    const Bytes plain = fromHex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51");
    const Bytes secret = fromHex("f58c4c04d6e5f1ba779eabfb5f7bfbd69cfc4e967edb808d679f777bc6702c7d");
    AESContext context;
    alignas(4) u8 in[32];
    alignas(4) u8 out[32];
    std::memcpy(in, plain.data(), 32);
    CHECK(NETAESCreate(&context, key.data(), 32, iv.data()));
    NETAESEncrypt(&context, reinterpret_cast<u32*>(out), reinterpret_cast<const u32*>(in), 32);
    CHECK(toBytes(out) == secret);
    CHECK(NETAESCreate(&context, key.data(), 32, iv.data()));
    NETAESDecrypt(&context, reinterpret_cast<u32*>(in), reinterpret_cast<const u32*>(out), 32);
    CHECK(toBytes(in) == plain);
    u32 digest[5];
    MATH_CalcSHA1(digest, reinterpret_cast<const u8*>("abc"), 3);
    CHECK(toBytes(digest) == fromHex("a9993e364706816aba3e25717850c26c9cd0d89d"));
}

// The checksum, the encryption, and the way of a message through PacketPack
void testCrypt() {
    MP::CryptMP crypt;
    // CRC-16 of "123456789", high byte first
    char text[11] = "123456789";
    CHECK(crypt.AddChecksum(text, sizeof(text), text, 9) == 1);
    const u16 sum = OSCalcCRC16(reinterpret_cast<const u8*>("123456789"), 9);
    CHECK(static_cast<uint8_t>(text[9]) == sum >> 8 && static_cast<uint8_t>(text[10]) == (sum & 0xFF));
    CHECK(crypt.AddChecksum(text, 10, text, 9) == 0);
    // Computed apart from this code: MT19937 with the seed 0xFC06A148, every second letter, and then each word is
    // combined with the one before it, both big-endian. The type of the match is 0 here.
    const Bytes key(crypt.GetKey(), crypt.GetKey() + crypt.GetKeySize());
    CHECK(key == fromHex("4a782d22280a777851243d3216744b6c3e1c27366235617f3b433454732a5c3a"));
    CHECK(key == Bytes(crypt.GetKey(), crypt.GetKey() + 32));

    atn::net::PacketPack* pack = MP::ManagerMP::Instance()->GetPacketPack();
    char message[64] = {};
    atn::net::FuncMessage* stage = pack->GetMessage(MP::FUNC_RULE_STAGE);
    const u32 value = 0x11223344;
    message[0] = MP::FUNC_RULE_STAGE;
    stage->Serialize(reinterpret_cast<atn::net::FuncMessagePayload*>(message + 4),
                     reinterpret_cast<const atn::net::FuncMessagePayload*>(&value));
    CHECK(std::memcmp(message + 4, "\x11\x22\x33\x44", 4) == 0);
    int size = 9; // with the end
    CHECK(crypt.Process(0, message, &size) != 0);
    const Bytes sent(crypt.GetEncrypted(), crypt.GetEncrypted() + size);
    CHECK(size > 9 + 2 + 16 - 1);
    int receivedSize = size;
    Bytes received = sent;
    CHECK(crypt.Process(1, reinterpret_cast<char*>(received.data()), &receivedSize) != 0);
    CHECK(std::memcmp(crypt.GetDecrypted(), message, 9) == 0);
    for (size_t i = 0; i < sent.size(); i++) {
        if (i >= sent.size() - 16 + 9 + 2) {
            break; // only changes what fills the block behind the checksum
        }
        received = sent;
        received[i] ^= 0x10;
        receivedSize = size;
        const bool isAccepted = crypt.Process(1, reinterpret_cast<char*>(received.data()), &receivedSize) != 0;
        CHECK(!isAccepted);
    }
}

void testProtocol() {
    using namespace tns::net;
    Packet packet;
    packet.type = Type::Query;
    packet.nonce = 0x01020304;
    const Bytes data = encode(packet);
    CHECK(data.size() > 4 && std::memcmp(data.data(), "TNMP", 4) == 0);
}

void testWords() {
    uint8_t data[8];
    tns_store_be64(data, 0x0102030405060708ull);
    CHECK(std::memcmp(data, "\x01\x02\x03\x04\x05\x06\x07\x08", 8) == 0);
    CHECK(tns_load_be64(data) == 0x0102030405060708ull && tns_load_be32(data + 4) == 0x05060708);
}

} // namespace

void tns_tests::testWire() {
    MP::ManagerMP::CreateInstances();
    testWords();
    testLayouts();
    testHeader();
    testMessages();
    testPlayer();
    testReceivedPlayer();
    testPlayerInfoStatus();
    testAlgorithms();
    testCrypt();
    testProtocol();
}
