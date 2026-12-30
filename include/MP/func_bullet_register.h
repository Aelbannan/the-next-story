#ifndef MP_FUNC_BULLET_REGISTER_H
#define MP_FUNC_BULLET_REGISTER_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_bullet_register : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 5; }
    virtual int GetPayloadSize() const { return 38; }
    virtual const char* GetWireLayout() const { return WIRE_BULLET_DATA; }
};

}  // namespace MP

#endif  // MP_FUNC_BULLET_REGISTER_H
