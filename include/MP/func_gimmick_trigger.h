#ifndef MP_FUNC_GIMMICK_TRIGGER_H
#define MP_FUNC_GIMMICK_TRIGGER_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_gimmick_trigger : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 6; }
    virtual int GetPayloadSize() const { return 31; }
};

}  // namespace MP

#endif  // MP_FUNC_GIMMICK_TRIGGER_H
