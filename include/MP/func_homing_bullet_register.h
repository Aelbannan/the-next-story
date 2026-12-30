#ifndef MP_FUNC_HOMING_BULLET_REGISTER_H
#define MP_FUNC_HOMING_BULLET_REGISTER_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_homing_bullet_register : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 58; }
    virtual int GetPayloadSize() const { return 68; }
    virtual const char* GetWireLayout() const { return WIRE_BULLET_DATA " b2 w7"; }
};

}  // namespace MP

#endif  // MP_FUNC_HOMING_BULLET_REGISTER_H
