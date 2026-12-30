#ifndef ATN_NET_FUNC_MESSAGE_H
#define ATN_NET_FUNC_MESSAGE_H

#include <string.h>

#include "atn/net/WireFormat.h"

#include <tns/endian.hpp>

namespace atn {
namespace net {

// Contents of one message; every message with a known layout derives its own struct from it.
// The names of these helper structs are descriptive, not recovered.
struct FuncMessagePayload {};

// Message as it is sent (0x8050E098): the kind of the message and the number of the message, then the payload.
// The payload is big-endian. So is the number, whose two bytes are always the same (see PacketPack::AddMessage).
struct FuncMessageRecord {
    unsigned char mId;      // +0x00
    tns::be_u16 mSequence;  // +0x02
};

// Stateless base of the MP::func_* message classes.
class FuncMessage {
public:
    // The number that PacketPack::GetMessageIndex gives for the message, FUNC_ in MP. Name descriptive.
    virtual int GetMessageIndex() const = 0;
    virtual int GetPayloadSize() const = 0;
    // Of the contents, see WireFormat.h. Not a part of the original game.
    virtual const char* GetWireLayout() const = 0;
    // Writes the contents as they are sent.
    virtual void Serialize(FuncMessagePayload* dst, const FuncMessagePayload* src) {
        if (src != 0) {
            ToWire(GetWireLayout(), dst, src);
        }
    }
    // Goes behind the contents; the mode 1 also reads them.
    virtual int Deserialize(FuncMessagePayload* dst, unsigned int size, char** cursor, unsigned int mode) {
        if (mode == 1 && *cursor != 0) {
            FromWire(GetWireLayout(), dst, *cursor);
        }
        int payloadSize = GetPayloadSize();
        *cursor += payloadSize;
        return payloadSize;
    }
    // Whether the message replaces one with the same key that still waits. Name descriptive.
    virtual bool IsReplacing() const = 0;
    // Compares a message that waits with a new one, both in the byte order of the host. Name descriptive.
    virtual bool IsSameKey(const FuncMessagePayload* waiting, const FuncMessagePayload* payload) const { return true; }

    // The id as FuncMessageRecord has it. Inlined in net::PacketPack::AddMessage, the name is descriptive.
    unsigned char GetRecordId() const { return GetMessageIndex(); }
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_FUNC_MESSAGE_H
