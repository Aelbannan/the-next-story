#ifndef MP_FUNC_GAME_START_H
#define MP_FUNC_GAME_START_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_game_start : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 34; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_GAME_START_H
