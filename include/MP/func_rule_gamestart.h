#ifndef MP_FUNC_RULE_GAMESTART_H
#define MP_FUNC_RULE_GAMESTART_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_rule_gamestart : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 15; }
    virtual int GetPayloadSize() const { return 60; }
    virtual const char* GetWireLayout() const { return "w15"; }
};

}  // namespace MP

#endif  // MP_FUNC_RULE_GAMESTART_H
