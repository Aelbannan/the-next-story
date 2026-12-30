#ifndef MP_FUNC_RULE_SCORE_LIMIT_H
#define MP_FUNC_RULE_SCORE_LIMIT_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_rule_score_limit : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 14; }
    virtual int GetPayloadSize() const { return 4; }
    virtual const char* GetWireLayout() const { return "w1"; }
};

}  // namespace MP

#endif  // MP_FUNC_RULE_SCORE_LIMIT_H
