#ifndef MP_FUNC_CLIENT_UPDATE_H
#define MP_FUNC_CLIENT_UPDATE_H

#include "atn/net/FuncMessage.h"
#include "atn/net/Manager.h"

namespace MP {

class func_client_update : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 33; }
    virtual int GetPayloadSize() const { return WIRE_SIZE; }
    virtual const char* GetWireLayout() const { return "b4 w2 " WIRE_NET_PLAYER_FLAGS " h16 w1"; }

    // The contents are an atn::net::Manager::Player with a name of 16-bit characters. wchar_t has 32 bits on some
    // hosts, so the structure itself cannot be sent.
    virtual void Serialize(atn::net::FuncMessagePayload* dst, const atn::net::FuncMessagePayload* src) {
        if (src == 0) {
            return;
        }
        const atn::net::Manager::Player& player = *static_cast<const atn::net::Manager::Player*>(src);
        char* out = reinterpret_cast<char*>(dst);
        memset(out, 0, WIRE_SIZE);
        out[0] = player.mId;
        memcpy(out + 4, &player.mProfile, 4);
        memcpy(out + 8, &player.mLatency, 4);
        memcpy(out + 12, &player.mFlags, 4);
        for (int i = 0; i < NAME_LENGTH - 1 && player.mName[i] != 0; i++) {
            const unsigned short code = static_cast<unsigned short>(player.mName[i]);
            memcpy(out + 16 + i * 2, &code, 2);
        }
        memcpy(out + 48, &player.mExp, 4);
        atn::net::ToWire(GetWireLayout(), out, out);
    }
    virtual int Deserialize(atn::net::FuncMessagePayload* dst, unsigned int size, char** cursor, unsigned int mode) {
        if (cursor == 0 || *cursor == 0) {
            return WIRE_SIZE;
        }
        if (mode == 1 && dst != 0 && size >= WIRE_SIZE) {
            char in[WIRE_SIZE];
            atn::net::FromWire(GetWireLayout(), in, *cursor);
            atn::net::Manager::Player& player = *static_cast<atn::net::Manager::Player*>(dst);
            player.mId = in[0];
            memcpy(&player.mProfile, in + 4, 4);
            memcpy(&player.mLatency, in + 8, 4);
            memcpy(&player.mFlags, in + 12, 4);
            for (int i = 0; i < NAME_LENGTH; i++) {
                unsigned short code;
                memcpy(&code, in + 16 + i * 2, 2);
                player.mName[i] = i < NAME_LENGTH - 1 ? static_cast<wchar_t>(code) : L'\0';
            }
            memcpy(&player.mExp, in + 48, 4);
        }
        *cursor += WIRE_SIZE;
        return WIRE_SIZE;
    }

private:
    enum { NAME_LENGTH = 16, WIRE_SIZE = 52 };
};

}  // namespace MP

#endif  // MP_FUNC_CLIENT_UPDATE_H
