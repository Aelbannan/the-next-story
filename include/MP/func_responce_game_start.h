#ifndef MP_FUNC_RESPONCE_GAME_START_H
#define MP_FUNC_RESPONCE_GAME_START_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_responce_game_start : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 60; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_RESPONCE_GAME_START_H
