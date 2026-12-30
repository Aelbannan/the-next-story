#ifndef MP_FUNC_SYNCALLMESSAGE_LOBBY_HOST_H
#define MP_FUNC_SYNCALLMESSAGE_LOBBY_HOST_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_syncallmessage_lobby_host : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 63; }
    virtual int GetPayloadSize() const { return 109; }
    virtual const char* GetWireLayout() const { return WIRE_LOBBY_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_SYNCALLMESSAGE_LOBBY_HOST_H
