#ifndef ATN_LH_BINARY_H
#define ATN_LH_BINARY_H

#include "atn/LoadHandle.h"

namespace atn {

class LH_Binary : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    const char* GetBuffer() const;  // 0x80470564
    char* GetBuffer();
    unsigned int GetSize() const;
};

} // namespace atn

#endif // ATN_LH_BINARY_H
