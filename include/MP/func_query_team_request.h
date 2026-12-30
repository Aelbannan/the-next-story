#ifndef MP_FUNC_QUERY_TEAM_REQUEST_H
#define MP_FUNC_QUERY_TEAM_REQUEST_H

#include "atn/net/FuncMessage.h"

namespace MP {

class func_query_team_request : public atn::net::FuncMessage {
public:
    virtual bool IsReplacing() const { return true; }
    virtual int GetMessageIndex() const { return 42; }
    virtual int GetPayloadSize() const { return 2; }
    virtual const char* GetWireLayout() const { return "b2"; }
};

}  // namespace MP

#endif  // MP_FUNC_QUERY_TEAM_REQUEST_H
