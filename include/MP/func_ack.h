#ifndef MP_FUNC_ACK_H
#define MP_FUNC_ACK_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_ack : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 41; }
    virtual int GetPayloadSize() const { return 9; }
    virtual const char* GetWireLayout() const { return "b1 w2"; }
};

}  // namespace MP

#endif  // MP_FUNC_ACK_H
