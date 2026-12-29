#ifndef ATN_LH_EFP_H
#define ATN_LH_EFP_H

#include "atn/LoadHandle.h"

namespace atn {

class EfpCore;

class LH_Efp : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    EfpCore* GetData() const;  // 0x80473C20, name descriptive
};

} // namespace atn

#endif // ATN_LH_EFP_H
