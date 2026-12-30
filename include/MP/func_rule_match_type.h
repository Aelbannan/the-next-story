#ifndef MP_FUNC_RULE_MATCH_TYPE_H
#define MP_FUNC_RULE_MATCH_TYPE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_rule_match_type : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 48; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_RULE_MATCH_TYPE_H
