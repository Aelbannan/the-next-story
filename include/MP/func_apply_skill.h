#ifndef MP_FUNC_APPLY_SKILL_H
#define MP_FUNC_APPLY_SKILL_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_apply_skill : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 10; }
    virtual int GetPayloadSize() const { return 140; }
    virtual const char* GetWireLayout() const { return "w34 b4"; }
};

}  // namespace MP

#endif  // MP_FUNC_APPLY_SKILL_H
