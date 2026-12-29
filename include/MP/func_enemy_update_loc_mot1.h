#ifndef MP_FUNC_ENEMY_UPDATE_LOC_MOT1_H
#define MP_FUNC_ENEMY_UPDATE_LOC_MOT1_H

#include "atn/net/FuncMessage.h"

namespace MP {

// The part of CharaMoveData (Manager2.cpp) that tells the characters apart.
struct EnemyUpdateLocMot1Payload : atn::net::FuncMessagePayload {
    unsigned char mField00[0x2C];
    unsigned int mId;
    unsigned char mIsEntry;
    // The nine bytes of MotionPacket follow.
};

class func_enemy_update_loc_mot1 : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual bool IsSameKey(const atn::net::FuncMessageRecord* record,
                           const atn::net::FuncMessagePayload* payload) const {
        const EnemyUpdateLocMot1Payload& a =
            static_cast<const atn::net::FuncMessageRecordOf<EnemyUpdateLocMot1Payload>*>(record)->mPayload;
        const EnemyUpdateLocMot1Payload& b = *static_cast<const EnemyUpdateLocMot1Payload*>(payload);
        if (a.mIsEntry != b.mIsEntry) {
            return false;
        }
        return a.mId == b.mId;
    }
    virtual int GetMessageIndex() const { return 29; }
    virtual int GetPayloadSize() const { return 58; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_UPDATE_LOC_MOT1_H
