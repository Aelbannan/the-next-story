#ifndef MP_FUNC_ENTER_SETTING_H
#define MP_FUNC_ENTER_SETTING_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_enter_setting : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 62; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_ENTER_SETTING_H
