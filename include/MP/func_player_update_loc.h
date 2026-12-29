#ifndef MP_FUNC_PLAYER_UPDATE_LOC_H
#define MP_FUNC_PLAYER_UPDATE_LOC_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_update_loc : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 1; }
    virtual int GetPayloadSize() const { return 44; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_UPDATE_LOC_H
