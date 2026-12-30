#ifndef MP_FUNC_START_RESULT_H
#define MP_FUNC_START_RESULT_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_start_result : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 57; }
    virtual int GetPayloadSize() const { return 20; }
    virtual const char* GetWireLayout() const { return "h8 w1"; }
};

}  // namespace MP

#endif  // MP_FUNC_START_RESULT_H
