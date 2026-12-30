#ifndef MP_FUNC_CHAT_H
#define MP_FUNC_CHAT_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_chat : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 50; }
    virtual int GetPayloadSize() const { return 4; }
    virtual const char* GetWireLayout() const { return "h2"; }
};

}  // namespace MP

#endif  // MP_FUNC_CHAT_H
