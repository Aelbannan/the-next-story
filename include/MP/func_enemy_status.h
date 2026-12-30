#ifndef MP_FUNC_ENEMY_STATUS_H
#define MP_FUNC_ENEMY_STATUS_H

#include "atn/net/FuncMessage.h"

namespace MP {

// The part of CharaData (Manager2.cpp) that tells the characters apart.
struct EnemyStatusPayload : atn::net::FuncMessagePayload {
    unsigned char mField00[0x12];
    unsigned char mField12_b0 : 6;
    unsigned char mIsEntry : 1;
    unsigned char mField12_b7 : 1;
    unsigned char mField13;
    unsigned char mId;
};

class func_enemy_status : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual bool IsSameKey(const atn::net::FuncMessagePayload* waiting,
                           const atn::net::FuncMessagePayload* payload) const {
        const EnemyStatusPayload& a = *static_cast<const EnemyStatusPayload*>(waiting);
        const EnemyStatusPayload& b = *static_cast<const EnemyStatusPayload*>(payload);
        if (a.mIsEntry != b.mIsEntry) {
            return false;
        }
        return a.mId == b.mId;
    }
    virtual int GetMessageIndex() const { return 25; }
    virtual int GetPayloadSize() const { return sizeof(EnemyStatusPayload); }
    virtual const char* GetWireLayout() const { return WIRE_CHARA_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_STATUS_H
