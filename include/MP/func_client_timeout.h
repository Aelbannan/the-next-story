#ifndef MP_FUNC_CLIENT_TIMEOUT_H
#define MP_FUNC_CLIENT_TIMEOUT_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_client_timeout : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 36; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_CLIENT_TIMEOUT_H
