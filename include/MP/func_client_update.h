#ifndef MP_FUNC_CLIENT_UPDATE_H
#define MP_FUNC_CLIENT_UPDATE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_client_update : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 33; }
    virtual int GetPayloadSize() const { return 52; }
};

}  // namespace MP

#endif  // MP_FUNC_CLIENT_UPDATE_H
