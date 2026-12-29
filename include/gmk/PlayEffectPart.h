#ifndef GMK_PLAYEFFECTPART_H
#define GMK_PLAYEFFECTPART_H

#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/static_string.h"

namespace gmk {

struct PlayEffectElem {
    atn::EffFile mEff;      // +0x00
    atn::EfpFile mEfp;      // +0x0C
    atn::static_string<32, char> mName;  // +0x18
};

}  // namespace gmk

#endif  // GMK_PLAYEFFECTPART_H
