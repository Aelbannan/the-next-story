#ifndef ATN_LOADXSCA_H
#define ATN_LOADXSCA_H

#include "atn/LoadCore.h"

namespace atn {

class XSCAObject;

class LoadXsca : public LoadCore {
public:
    explicit LoadXsca(const char* name) : LoadCore(name), mXscaData(0) {}
    virtual ~LoadXsca();
    virtual void Setup();

    XSCAObject* mXscaData; // +0x5C
};

} // namespace atn

#endif // ATN_LOADXSCA_H
