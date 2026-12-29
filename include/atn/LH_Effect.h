#ifndef ATN_LH_EFFECT_H
#define ATN_LH_EFFECT_H

#include "atn/LoadHandle.h"

namespace atn {

namespace eff {
struct NB_EFF;
}

class LH_Effect : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    eff::NB_EFF* GetEffect() const;  // 0x804738C4, name descriptive
};

} // namespace atn

#endif // ATN_LH_EFFECT_H
