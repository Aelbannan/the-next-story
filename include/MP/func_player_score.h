#ifndef MP_FUNC_PLAYER_SCORE_H
#define MP_FUNC_PLAYER_SCORE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_score : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 52; }
    virtual int GetPayloadSize() const { return 2; }
    virtual const char* GetWireLayout() const { return "b2"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_SCORE_H
