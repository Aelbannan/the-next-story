#ifndef MP_FUNC_PLAYER_INFO_STATUS_H
#define MP_FUNC_PLAYER_INFO_STATUS_H

#include "atn/net/FuncMessage.h"

namespace MP {

struct PlayerInfoStatus : atn::net::FuncMessagePayload {
    int mField00;
    int mField04;
    int mField08;
    int mField0C;
    int mField10;
    int mField14;
    int mField18;
    int mField1C;
    int mField20;
    char mField24[0x20];
    char mField44[0x10];
    char mField54[8];
    char mField5C[0x20];
};

// The same without the two 32-byte blocks, which are cleared on arrival.
struct PlayerInfoStatusPayload : atn::net::FuncMessagePayload {
    int mField00;
    int mField04;
    int mField08;
    int mField0C;
    int mField10;
    int mField14;
    int mField18;
    int mField1C;
    int mField20;
    char mField44[0x10];
    char mField54[8];
};

class func_player_info_status : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 22; }
    virtual void Serialize(atn::net::FuncMessagePayload* dst, const atn::net::FuncMessagePayload* src) {
        if (src != 0) {
            const PlayerInfoStatus* info = static_cast<const PlayerInfoStatus*>(src);
            PlayerInfoStatusPayload* payload = static_cast<PlayerInfoStatusPayload*>(dst);
            memcpy(&payload->mField00, &info->mField00, sizeof(payload->mField00));
            memcpy(&payload->mField04, &info->mField04, sizeof(payload->mField04));
            memcpy(&payload->mField08, &info->mField08, sizeof(payload->mField08));
            memcpy(&payload->mField0C, &info->mField0C, sizeof(payload->mField0C));
            memcpy(&payload->mField10, &info->mField10, sizeof(payload->mField10));
            memcpy(&payload->mField14, &info->mField14, sizeof(payload->mField14));
            memcpy(&payload->mField18, &info->mField18, sizeof(payload->mField18));
            memcpy(&payload->mField1C, &info->mField1C, sizeof(payload->mField1C));
            memcpy(&payload->mField20, &info->mField20, sizeof(payload->mField20));
            memcpy(&payload->mField44, &info->mField44, sizeof(payload->mField44));
            memcpy(&payload->mField54, &info->mField54, sizeof(payload->mField54));
            atn::net::ToWire(GetWireLayout(), payload, payload);
        }
    }
    virtual int GetPayloadSize() const { return sizeof(PlayerInfoStatusPayload); }
    virtual const char* GetWireLayout() const { return "w15"; }
    virtual int Deserialize(atn::net::FuncMessagePayload* dst, unsigned int size, char** cursor, unsigned int mode) {
        if (mode == 1 && *cursor != 0) {
            PlayerInfoStatus* info = static_cast<PlayerInfoStatus*>(dst);
            memcpy(&info->mField00, *cursor, sizeof(info->mField00));
            *cursor += sizeof(info->mField00);
            memcpy(&info->mField04, *cursor, sizeof(info->mField04));
            *cursor += sizeof(info->mField04);
            memcpy(&info->mField08, *cursor, sizeof(info->mField08));
            *cursor += sizeof(info->mField08);
            memcpy(&info->mField0C, *cursor, sizeof(info->mField0C));
            *cursor += sizeof(info->mField0C);
            memcpy(&info->mField10, *cursor, sizeof(info->mField10));
            *cursor += sizeof(info->mField10);
            memcpy(&info->mField14, *cursor, sizeof(info->mField14));
            *cursor += sizeof(info->mField14);
            memcpy(&info->mField18, *cursor, sizeof(info->mField18));
            *cursor += sizeof(info->mField18);
            memcpy(&info->mField1C, *cursor, sizeof(info->mField1C));
            *cursor += sizeof(info->mField1C);
            memcpy(&info->mField20, *cursor, sizeof(info->mField20));
            *cursor += sizeof(info->mField20);
            memset(info->mField24, 0, sizeof(info->mField24));
            memcpy(info->mField44, *cursor, sizeof(info->mField44));
            *cursor += sizeof(info->mField44);
            memcpy(info->mField54, *cursor, sizeof(info->mField54));
            *cursor += sizeof(info->mField54);
            memset(info->mField5C, 0, sizeof(info->mField5C));
            // All of it are numbers with 32 bits.
            atn::net::FromWire("w31", info, info);
            // The original has no return here. The only caller, PacketPack, ignores the size.
            return GetPayloadSize();
        } else {
            int payloadSize = GetPayloadSize();
            *cursor += payloadSize;
            return payloadSize;
        }
    }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_INFO_STATUS_H
