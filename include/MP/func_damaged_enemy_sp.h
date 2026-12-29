#ifndef MP_FUNC_DAMAGED_ENEMY_SP_H
#define MP_FUNC_DAMAGED_ENEMY_SP_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_damaged_enemy_sp : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 30; }
    virtual int GetPayloadSize() const { return 15; }
};

}  // namespace MP

#endif  // MP_FUNC_DAMAGED_ENEMY_SP_H
