#ifndef MP_FUNC_PLAYER_INFO_WEAPON_H
#define MP_FUNC_PLAYER_INFO_WEAPON_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_info_weapon : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 21; }
    virtual int GetPayloadSize() const { return 8; }
    virtual const char* GetWireLayout() const { return "w2"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_INFO_WEAPON_H
