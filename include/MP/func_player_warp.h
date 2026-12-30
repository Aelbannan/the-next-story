#ifndef MP_FUNC_PLAYER_WARP_H
#define MP_FUNC_PLAYER_WARP_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_warp : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 49; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_WARP_H
