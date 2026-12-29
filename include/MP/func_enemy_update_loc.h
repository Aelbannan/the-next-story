#ifndef MP_FUNC_ENEMY_UPDATE_LOC_H
#define MP_FUNC_ENEMY_UPDATE_LOC_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_enemy_update_loc : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 28; }
    virtual int GetPayloadSize() const { return 49; }
};

}  // namespace MP

#endif  // MP_FUNC_ENEMY_UPDATE_LOC_H
