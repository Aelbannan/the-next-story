#include "revoex/net_mem.h"

#include <string.h>

// 0x80698A2C: like memmove, the buffers may overlap. The game copies whole cache blocks with inline assembly.
void* NETMemCpy(void* dst, const void* src, u32 size) {
    if (size == 0) {
        return dst;
    }
    return memmove(dst, src, size);
}
