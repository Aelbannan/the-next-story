#ifndef MP_FUNC_ENEMY_STATUS_SP_H
#define MP_FUNC_ENEMY_STATUS_SP_H

#include "atn/net/FuncMessage.h"

namespace MP {

// The part of EnemyData (Manager2.cpp) that tells the enemies apart.
struct EnemyStatusSpPayload : atn::net::FuncMessagePayload {
    unsigned char mField00[0x14];
    unsigned char mId;
    unsigned char mSync[0x10];
};

class func_enemy_status_sp : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual bool IsSameKey(const atn::net::FuncMessagePayload* waiting,
                           const atn::net::FuncMessagePayload* payload) const {
        const EnemyStatusSpPayload& a = *static_cast<const EnemyStatusSpPayload*>(waiting);
        const EnemyStatusSpPayload& b = *static_cast<const EnemyStatusSpPayload*>(payload);
        return a.mId == b.mId;
    }
    virtual int GetMessageIndex() const { return 26; }
    virtual int GetPayloadSize() const { return sizeof(EnemyStatusSpPayload); }
    virtual const char* GetWireLayout() const { return WIRE_CHARA_DATA " b16"; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_STATUS_SP_H
