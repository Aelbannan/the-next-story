#ifndef MP_FUNC_PLAY_MESSAGE_H
#define MP_FUNC_PLAY_MESSAGE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_play_message : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 9; }
    virtual int GetPayloadSize() const { return 8; }
    virtual const char* GetWireLayout() const { return "w2"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAY_MESSAGE_H
