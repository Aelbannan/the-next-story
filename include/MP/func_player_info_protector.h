#ifndef MP_FUNC_PLAYER_INFO_PROTECTOR_H
#define MP_FUNC_PLAYER_INFO_PROTECTOR_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_player_info_protector : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 20; }
    virtual int GetPayloadSize() const { return 80; }
    virtual const char* GetWireLayout() const { return "w2 {1,1,8,6} b2 w17"; }
};

}  // namespace MP

#endif  // MP_FUNC_PLAYER_INFO_PROTECTOR_H
