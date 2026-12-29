#ifndef MP_FUNC_PLAYER_UPDATE_LOC_MOT1_H
#define MP_FUNC_PLAYER_UPDATE_LOC_MOT1_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_update_loc_mot1 : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 4; }
    virtual int GetPayloadSize() const { return 53; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_UPDATE_LOC_MOT1_H
