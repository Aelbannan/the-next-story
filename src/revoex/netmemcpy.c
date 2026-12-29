#include "revoex/net_mem.h"

#include <revolution/OS.h>

// Copies and fills memory with whole cache blocks.
//
// The counted loops are inline assembly like in the game: they load the counter without a test for zero (0x80698B4C,
// 0x80698E68), which no loop in C does with this compiler.

static inline void CopySmall(u8* dst, const u8* src, u32 size) {
    register u32 value;
    register u32 bytes = size & 3;
    register const u8* from = src;
    register u8* to = dst;
    register u32 words = size >> 2;

    if (words != 0) {
        asm {
            mtctr words
        copyWord:
            lwz value, 0(from)
            addi from, from, 4
            stw value, 0(to)
            addi to, to, 4
            bdnz copyWord
        }
    }
    if (bytes != 0) {
        asm {
            mtctr bytes
        copyByte:
            lbz value, 0(from)
            addi from, from, 1
            stb value, 0(to)
            addi to, to, 1
            bdnz copyByte
        }
    }
}

static inline u8* CopyMemory(u8* to, const u8* from, u32 size) {
    u8* start = to;

    if (to == from) {
        return to;
    }
    if (to > from && to < from + size) {
        // The end of the source would be overwritten: copy backwards.
        register u8* d = to + size;
        register const u8* s = from + size;
        register u32 words = size >> 2;
        register u32 bytes = size & 3;
        register u32 value;

        if (bytes != 0) {
            asm {
                mtctr bytes
            backByte:
                lbzu value, -1(s)
                stbu value, -1(d)
                bdnz backByte
            }
        }
        if (words != 0) {
            asm {
                mtctr words
            backWord:
                lwzu value, -4(s)
                stwu value, -4(d)
                bdnz backWord
            }
        }
    } else {
        if ((to <= from - 32 || to >= from) && size >= 64) {
            u32 blockSize;
            register u32 a;
            u32 offset;
            register u32 b;
            register u32 last;
            register u32 next;
            register u32 value;
            register u32 blocks;
            u32 alignment;
            register const u8* s;
            register u8* d;

            offset = (u32)to & 31;
            if (offset != 0) {
                offset = 32 - offset;
                CopySmall(to, from, offset);
                to += offset;
                from += offset;
                size -= offset;
            }
            s = from;
            d = to;
            blockSize = size & ~31;
            blocks = size >> 5;
            alignment = (u32)from & 3;
            switch (alignment) {
                case 0:
                    asm {
                        mtctr blocks
                    copyBlock:
                        dcbz 0, d
                        lwz a, 0(s)
                        lwz b, 4(s)
                        stw a, 0(d)
                        stw b, 4(d)
                        lwz a, 8(s)
                        lwz b, 12(s)
                        stw a, 8(d)
                        stw b, 12(d)
                        lwz a, 16(s)
                        lwz b, 20(s)
                        stw a, 16(d)
                        stw b, 20(d)
                        lwz a, 24(s)
                        lwz b, 28(s)
                        addi s, s, 32
                        stw a, 24(d)
                        stw b, 28(d)
                        addi d, d, 32
                        bdnz copyBlock
                    }
                    break;
                case 1:
                    // The source is 1 byte behind a word: every word comes from two of them.
                    last = *(const u32*)(from - 1);
                    asm {
                        mtctr blocks
                        addi s, s, 3
                        slwi last, last, 8
                    copyBlock1:
                        dcbz 0, d
                        lwz a, 0(s)
                        lwz b, 4(s)
                        rlwimi last, a, 8, 24, 31
                        slwi value, a, 8
                        stw last, 0(d)
                        rlwimi value, b, 8, 24, 31
                        slwi next, b, 8
                        lwz a, 8(s)
                        stw value, 4(d)
                        rlwimi next, a, 8, 24, 31
                        slwi value, a, 8
                        lwz b, 12(s)
                        stw next, 8(d)
                        rlwimi value, b, 8, 24, 31
                        slwi last, b, 8
                        lwz a, 16(s)
                        stw value, 12(d)
                        rlwimi last, a, 8, 24, 31
                        slwi value, a, 8
                        lwz b, 20(s)
                        stw last, 16(d)
                        rlwimi value, b, 8, 24, 31
                        slwi next, b, 8
                        lwz a, 24(s)
                        stw value, 20(d)
                        rlwimi next, a, 8, 24, 31
                        slwi value, a, 8
                        lwz b, 28(s)
                        addi s, s, 32
                        stw next, 24(d)
                        rlwimi value, b, 8, 24, 31
                        slwi last, b, 8
                        stw value, 28(d)
                        addi d, d, 32
                        bdnz copyBlock1
                    }
                    break;
                case 2:
                    last = *(const u32*)(from - 2);
                    asm {
                        mtctr blocks
                        addi s, s, 2
                        slwi last, last, 16
                    copyBlock2:
                        dcbz 0, d
                        lwz a, 0(s)
                        lwz b, 4(s)
                        rlwimi last, a, 16, 16, 31
                        slwi value, a, 16
                        stw last, 0(d)
                        rlwimi value, b, 16, 16, 31
                        slwi next, b, 16
                        lwz a, 8(s)
                        stw value, 4(d)
                        rlwimi next, a, 16, 16, 31
                        slwi value, a, 16
                        lwz b, 12(s)
                        stw next, 8(d)
                        rlwimi value, b, 16, 16, 31
                        slwi last, b, 16
                        lwz a, 16(s)
                        stw value, 12(d)
                        rlwimi last, a, 16, 16, 31
                        slwi value, a, 16
                        lwz b, 20(s)
                        stw last, 16(d)
                        rlwimi value, b, 16, 16, 31
                        slwi next, b, 16
                        lwz a, 24(s)
                        stw value, 20(d)
                        rlwimi next, a, 16, 16, 31
                        slwi value, a, 16
                        lwz b, 28(s)
                        addi s, s, 32
                        stw next, 24(d)
                        rlwimi value, b, 16, 16, 31
                        slwi last, b, 16
                        stw value, 28(d)
                        addi d, d, 32
                        bdnz copyBlock2
                    }
                    break;
                case 3:
                    last = *(const u32*)(from - 3);
                    asm {
                        mtctr blocks
                        addi s, s, 1
                        slwi last, last, 24
                    copyBlock3:
                        dcbz 0, d
                        lwz a, 0(s)
                        lwz b, 4(s)
                        rlwimi last, a, 24, 8, 31
                        slwi value, a, 24
                        stw last, 0(d)
                        rlwimi value, b, 24, 8, 31
                        slwi next, b, 24
                        lwz a, 8(s)
                        stw value, 4(d)
                        rlwimi next, a, 24, 8, 31
                        slwi value, a, 24
                        lwz b, 12(s)
                        stw next, 8(d)
                        rlwimi value, b, 24, 8, 31
                        slwi last, b, 24
                        lwz a, 16(s)
                        stw value, 12(d)
                        rlwimi last, a, 24, 8, 31
                        slwi value, a, 24
                        lwz b, 20(s)
                        stw last, 16(d)
                        rlwimi value, b, 24, 8, 31
                        slwi next, b, 24
                        lwz a, 24(s)
                        stw value, 20(d)
                        rlwimi next, a, 24, 8, 31
                        slwi value, a, 24
                        lwz b, 28(s)
                        addi s, s, 32
                        stw next, 24(d)
                        rlwimi value, b, 24, 8, 31
                        slwi last, b, 24
                        stw value, 28(d)
                        addi d, d, 32
                        bdnz copyBlock3
                    }
                    break;
            }
            to += blockSize;
            from += blockSize;
            size -= blockSize;
        }
        CopySmall(to, from, size);
    }
    return start;
}

// 0x80698A2C: like memmove
void* NETMemCpy(void* dst, const void* src, u32 size) {
    return CopyMemory(dst, src, size);
}
