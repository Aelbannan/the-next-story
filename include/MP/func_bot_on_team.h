#ifndef MP_FUNC_BOT_ON_TEAM_H
#define MP_FUNC_BOT_ON_TEAM_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_bot_on_team : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 40; }
    virtual int GetPayloadSize() const { return 16; }
    virtual const char* GetWireLayout() const { return "b16"; }
};

}  // namespace MP

#endif  // MP_FUNC_BOT_ON_TEAM_H
