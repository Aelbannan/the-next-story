#ifndef NW4R_UT_RES_ENDIAN_H
#define NW4R_UT_RES_ENDIAN_H
#include <nw4r/types_nw4r.h>

#include <tns/arena.hpp>
#include <tns/endian.hpp>

#include <nw4r/math/math_types.h>

#include <revolution/GX.h>
#include <revolution/OS.h>

#include <cstdlib>

// Types for the fields of resource files. The files stay in memory exactly as
// they are on the disc, in big endian: a field converts when it is read or
// written. There is no pass that swaps a file, so it does not matter how often
// a file is set up, and data for the GX (display lists, vertices, textures) is
// never touched.
//
// Do not pass such a field through `...` (printf) and do not take a pointer to
// one as a pointer to the native type.

namespace nw4r {

using tns::be_f32;
using tns::be_s16;
using tns::be_s32;
using tns::be_u16;
using tns::be_u32;

namespace ut {

/******************************************************************************
 *
 * ResEnum
 *
 ******************************************************************************/
// 32-bit enumeration in a file. (Not BE<TEnum>: the swapped value is none of
// the enumeration, and loading it as one is undefined behaviour.)
template <typename TEnum> struct ResEnum {
    be_u32 value; // at 0x0

    ResEnum() = default;
    ResEnum(TEnum e) : value(static_cast<u32>(e)) {}

    TEnum get() const {
        return static_cast<TEnum>(value.get());
    }
    operator TEnum() const {
        return get();
    }
    ResEnum& operator=(TEnum e) {
        value = static_cast<u32>(e);
        return *this;
    }
};

/******************************************************************************
 *
 * ResPtr
 *
 ******************************************************************************/
// 32-bit slot of a file that the game fills with a pointer at runtime. On the
// console it holds the address; here it holds the physical address of the
// console, which is an offset into the arena (tns/arena.hpp). The target may
// be in another file, so an offset from the slot would not always fit.
//
// Everything that the game loads is in the arena. A target outside of it cannot
// be stored: that is an error, and it stops here rather than at the first use
// of a cut pointer.
inline u32 EncodeResPtr(const void* pPtr) {
    if (pPtr == NULL) {
        return 0;
    }

    if (!tns::arena::contains(pPtr)) {
        OSReport("nw4r: %p is not in the arena, it cannot be stored in a "
                 "resource file\n",
                 pPtr);
        std::abort();
    }

    return tns::arena::toPhysical(pPtr);
}

inline void* DecodeResPtr(u32 addr) {
    return tns::arena::toCached(addr);
}

template <typename T> struct ResPtr {
    be_u32 addr; // at 0x0 (0 = NULL)

    T* get() const {
        return static_cast<T*>(DecodeResPtr(addr));
    }
    operator T*() const {
        return get();
    }
    T* operator->() const {
        return get();
    }
    ResPtr& operator=(T* pPtr) {
        addr = EncodeResPtr(pPtr);
        return *this;
    }
};

/******************************************************************************
 *
 * Structures of the GX
 *
 ******************************************************************************/
struct ResColorS10 {
    be_s16 r; // at 0x0
    be_s16 g; // at 0x2
    be_s16 b; // at 0x4
    be_s16 a; // at 0x6

    operator GXColorS10() const {
        GXColorS10 color = {r, g, b, a};
        return color;
    }
};

/******************************************************************************
 *
 * Vectors and matrices
 *
 ******************************************************************************/
struct ResVec2 {
    be_f32 x; // at 0x0
    be_f32 y; // at 0x4

    ResVec2& operator=(const math::_VEC2& rVec) {
        x = rVec.x;
        y = rVec.y;
        return *this;
    }
    operator math::VEC2() const {
        return math::VEC2(x, y);
    }
};

struct ResVec3 {
    be_f32 x; // at 0x0
    be_f32 y; // at 0x4
    be_f32 z; // at 0x8

    ResVec3& operator=(const math::_VEC3& rVec) {
        x = rVec.x;
        y = rVec.y;
        z = rVec.z;
        return *this;
    }
    operator math::VEC3() const {
        return math::VEC3(x, y, z);
    }
};

struct ResMtx34 {
    be_f32 m[3][4]; // at 0x0

    ResMtx34& operator=(const math::_MTX34& rMtx) {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 4; j++) {
                m[i][j] = rMtx.m[i][j];
            }
        }
        return *this;
    }
    operator math::MTX34() const {
        math::MTX34 mtx;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 4; j++) {
                mtx.m[i][j] = m[i][j];
            }
        }
        return mtx;
    }
};

static_assert(sizeof(ResVec2) == 8);
static_assert(sizeof(ResVec3) == 12);
static_assert(sizeof(ResMtx34) == 48);
static_assert(sizeof(ResEnum<GXTexFmt>) == 4);
static_assert(sizeof(ResPtr<void>) == 4);
static_assert(sizeof(ResColorS10) == 8);

} // namespace ut
} // namespace nw4r

#endif
