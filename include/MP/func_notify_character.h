#ifndef MP_FUNC_NOTIFY_CHARACTER_H
#define MP_FUNC_NOTIFY_CHARACTER_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_notify_character : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 45; }
    virtual int GetPayloadSize() const { return 1; }
    virtual const char* GetWireLayout() const { return "b1"; }
};

}  // namespace MP

#endif  // MP_FUNC_NOTIFY_CHARACTER_H
