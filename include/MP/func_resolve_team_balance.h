#ifndef MP_FUNC_RESOLVE_TEAM_BALANCE_H
#define MP_FUNC_RESOLVE_TEAM_BALANCE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_resolve_team_balance : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 32; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_RESOLVE_TEAM_BALANCE_H
