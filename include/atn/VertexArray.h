#pragma once
#ifndef ATN_VERTEXARRAY_H
#define ATN_VERTEXARRAY_H

#include <revolution/GX.h>
#include <types.h>

// GXSetArray with the size of the array. The graphics chip reads what the indices ask for, but a host uploads whole
// arrays, and has to know them.
namespace atn {

typedef void (*SetVertexArrayFn)(GXAttr attr, const void* base, u32 size, u8 stride);

// Set by the host's GX. Without one, SetVertexArray is GXSetArray.
inline SetVertexArrayFn gHostSetVertexArray = nullptr;

inline void SetVertexArray(GXAttr attr, const void* base, u32 size, u8 stride) {
    if (gHostSetVertexArray != nullptr) {
        gHostSetVertexArray(attr, base, size, stride);
    } else {
        GXSetArray(attr, base, stride);
    }
}

}  // namespace atn

#endif  // ATN_VERTEXARRAY_H
