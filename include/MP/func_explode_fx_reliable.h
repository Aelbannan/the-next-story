#ifndef MP_FUNC_EXPLODE_FX_RELIABLE_H
#define MP_FUNC_EXPLODE_FX_RELIABLE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_explode_fx_reliable : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 64; }
    virtual int GetPayloadSize() const { return 31; }
    virtual const char* GetWireLayout() const { return "w7 {1,7} b2"; }
};

}  // namespace MP

#endif  // MP_FUNC_EXPLODE_FX_RELIABLE_H
