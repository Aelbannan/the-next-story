#ifndef MP_FUNC_PLAYER_NOTREADY_H
#define MP_FUNC_PLAYER_NOTREADY_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_notready : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 17; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_NOTREADY_H
