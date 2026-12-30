#ifndef MP_FUNC_PLAYER_LOAD_END_H
#define MP_FUNC_PLAYER_LOAD_END_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_load_end : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 23; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_LOAD_END_H
