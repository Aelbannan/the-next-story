#ifndef MP_FUNC_HIT_FORCE_H
#define MP_FUNC_HIT_FORCE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_hit_force : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 7; }
    virtual int GetPayloadSize() const { return 38; }
};

}  // namespace MP

#endif  // MP_FUNC_HIT_FORCE_H
