#ifndef MP_FUNC_SYNC_COMPLETE_H
#define MP_FUNC_SYNC_COMPLETE_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_sync_complete : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return false; }
    virtual int GetMessageIndex() const { return 56; }
    virtual int GetPayloadSize() const { return 0; }
    virtual const char* GetWireLayout() const { return ""; }
};

}  // namespace MP

#endif  // MP_FUNC_SYNC_COMPLETE_H
