#ifndef MP_FUNC_PLAYER_INFO_H
#define MP_FUNC_PLAYER_INFO_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_info : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 19; }
    virtual int GetPayloadSize() const { return 32; }
    virtual const char* GetWireLayout() const { return WIRE_PLAYER_STATE_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_INFO_H
