#ifndef MP_FUNC_PLAYER_STATUS_H
#define MP_FUNC_PLAYER_STATUS_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_status : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 2; }
    virtual int GetPayloadSize() const { return 21; }
    virtual const char* GetWireLayout() const { return WIRE_CHARA_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_STATUS_H
