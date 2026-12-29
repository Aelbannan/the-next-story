#pragma once

// Depths that are equal on the Wii. GX compares 24 bits, in which the pieces of a layout that lie in one plane of the
// world have the same depth and pass GX_LEQUAL. Aurora compares reversed floats, which are up to 256 times as fine
// at the distance of the menus: there the rounding of each vertex decides, and a piece that wrote its depth cuts holes
// into the texts on top of it.
//
// So what does not write depth itself comes nearer by about one step of the 24 bits, less than 0.01% of its distance.

#include <types.h>

// Of Aurora (dolphin/gx/GXAurora.h), whose headers cannot be included here. Does nothing in the headless build.
extern "C" void GX2SetPolygonOffset(f32 frontOffset, f32 frontScale, f32 backOffset, f32 backScale, f32 clamp);

namespace tns {
namespace depth_tie {

inline void set(bool isTolerant) {
    const f32 offset = isTolerant ? -256.0f : 0.0f;  // in the last places of the float
    GX2SetPolygonOffset(offset, 0.0f, offset, 0.0f, 0.0f);
}

}  // namespace depth_tie
}  // namespace tns
