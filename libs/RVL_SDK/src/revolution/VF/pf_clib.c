#include <revolution/VF/VFInternal.h>

void* VFipf_memset(void* dest, int value, u32 size) {
    u8* p = dest;
    u32 pattern;
    u32* words;

    while (((u32)p & 3) != 0 && size != 0) {
        *p++ = value;
        size--;
    }

    pattern = value | (value << 8);
    pattern |= (value << 24) | (value << 16);
    words = (u32*)p;
    while (size > 3) {
        *words++ = pattern;
        size -= 4;
    }

    p = (u8*)words;
    while (size != 0) {
        *p++ = value;
        size--;
    }

    return dest;
}
