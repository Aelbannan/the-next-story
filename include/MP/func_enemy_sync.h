#ifndef MP_FUNC_ENEMY_SYNC_H
#define MP_FUNC_ENEMY_SYNC_H

#include "atn/net/FuncMessage.h"

namespace MP {

// The part of StatusData (Manager2.cpp) that tells the characters apart.
struct EnemySyncPayload : atn::net::FuncMessagePayload {
    unsigned char mField00[8];
    unsigned char mField08_b0 : 3;
    unsigned char mIsEntry : 1;
    unsigned char mField08_b4 : 4;
    unsigned char mId;
};

class func_enemy_sync : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual bool IsSameKey(const atn::net::FuncMessagePayload* waiting,
                           const atn::net::FuncMessagePayload* payload) const {
        const EnemySyncPayload& a = *static_cast<const EnemySyncPayload*>(waiting);
        const EnemySyncPayload& b = *static_cast<const EnemySyncPayload*>(payload);
        if (a.mIsEntry != b.mIsEntry) {
            return false;
        }
        return a.mId == b.mId;
    }
    virtual int GetMessageIndex() const { return 27; }
    virtual int GetPayloadSize() const { return sizeof(EnemySyncPayload); }
    virtual const char* GetWireLayout() const { return WIRE_STATUS_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_SYNC_H
