#include "revoex/net_mem.h"

#include <string.h>

// 0x80698DEC: like memset, only the low byte of the value counts. The game fills whole cache blocks with inline
// assembly.
void* NETMemSet(void* dst, u32 value, u32 size) {
    if (size == 0) {
        return dst;
    }
    return memset(dst, (u8)value, size);
}
