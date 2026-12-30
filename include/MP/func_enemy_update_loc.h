#ifndef MP_FUNC_ENEMY_UPDATE_LOC_H
#define MP_FUNC_ENEMY_UPDATE_LOC_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_enemy_update_loc : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 28; }
    virtual int GetPayloadSize() const { return 49; }
    virtual const char* GetWireLayout() const { return WIRE_MOVE_DATA " w1 b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_UPDATE_LOC_H
