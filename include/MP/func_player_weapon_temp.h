#ifndef MP_FUNC_PLAYER_WEAPON_TEMP_H
#define MP_FUNC_PLAYER_WEAPON_TEMP_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_weapon_temp : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 31; }
    virtual int GetPayloadSize() const { return 5; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_WEAPON_TEMP_H
