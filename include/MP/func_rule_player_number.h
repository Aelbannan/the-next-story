#ifndef MP_FUNC_RULE_PLAYER_NUMBER_H
#define MP_FUNC_RULE_PLAYER_NUMBER_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_rule_player_number : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 39; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_RULE_PLAYER_NUMBER_H
