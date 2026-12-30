#ifndef MP_FUNC_PLAYER_SYNC_H
#define MP_FUNC_PLAYER_SYNC_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_sync : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 3; }
    virtual int GetPayloadSize() const { return 10; }
    virtual const char* GetWireLayout() const { return WIRE_STATUS_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_SYNC_H
