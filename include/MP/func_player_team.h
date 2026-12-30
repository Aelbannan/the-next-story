#ifndef MP_FUNC_PLAYER_TEAM_H
#define MP_FUNC_PLAYER_TEAM_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_team : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 18; }
    virtual int GetPayloadSize() const { return 4; }
    virtual const char* GetWireLayout() const { return "w1"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_TEAM_H
