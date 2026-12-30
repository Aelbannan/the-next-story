#ifndef MP_FUNC_PLAYER_LIFE_H
#define MP_FUNC_PLAYER_LIFE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_life : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 47; }
    virtual int GetPayloadSize() const { return 3; }
    virtual const char* GetWireLayout() const { return "b3"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_LIFE_H
