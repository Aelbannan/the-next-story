#ifndef MP_FUNC_PLAYER_INFO_FOR_HOST_H
#define MP_FUNC_PLAYER_INFO_FOR_HOST_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_info_for_host : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 44; }
    virtual int GetPayloadSize() const { return 91; }
    virtual const char* GetWireLayout() const { return WIRE_PLAYER_STATE_DATA " b59"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_INFO_FOR_HOST_H
