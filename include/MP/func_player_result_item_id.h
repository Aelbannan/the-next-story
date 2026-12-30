#ifndef MP_FUNC_PLAYER_RESULT_ITEM_ID_H
#define MP_FUNC_PLAYER_RESULT_ITEM_ID_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_result_item_id : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 53; }
    virtual int GetPayloadSize() const { return 8; }
    virtual const char* GetWireLayout() const { return "w2"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_RESULT_ITEM_ID_H
