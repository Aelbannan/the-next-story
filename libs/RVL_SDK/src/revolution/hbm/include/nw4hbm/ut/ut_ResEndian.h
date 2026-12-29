#ifndef NW4HBM_UT_RES_ENDIAN_H
#define NW4HBM_UT_RES_ENDIAN_H
#include <nw4hbm/types_nw4hbm.h>

#include <nw4hbm/math/math_types.h>

#include <tns/endian.hpp>

#include <revolution/GX.h>

// Types for the fields of resource files, as in nw4r/ut/ut_ResEndian.h. The
// files stay in memory exactly as they are on the disc, in big endian: a field
// converts when it is read or written, and offsets stay offsets.
//
// Do not pass such a field through `...` (printf) and do not take a pointer to
// one as a pointer to the native type.

namespace nw4hbm {

using tns::be_f32;
using tns::be_s16;
using tns::be_s32;
using tns::be_u16;
using tns::be_u32;

namespace ut {

struct ResColorS10 {
    be_s16 r; // at 0x0
    be_s16 g; // at 0x2
    be_s16 b; // at 0x4
    be_s16 a; // at 0x6
};

struct ResVec2 {
    be_f32 x; // at 0x0
    be_f32 y; // at 0x4

    operator math::VEC2() const {
        return math::VEC2(x, y);
    }
};

struct ResVec3 {
    be_f32 x; // at 0x0
    be_f32 y; // at 0x4
    be_f32 z; // at 0x8

    operator math::VEC3() const {
        return math::VEC3(x, y, z);
    }
};

static_assert(sizeof(ResColorS10) == 8);
static_assert(sizeof(ResVec2) == 8);
static_assert(sizeof(ResVec3) == 12);

} // namespace ut
} // namespace nw4hbm

#endif
