#include "revoex/net_mem.h"

#include <revolution/OS.h>

// Copies and fills memory with whole cache blocks.
//
// The counted loops are inline assembly like in the game: they load the counter without a test for zero (0x80698B4C,
// 0x80698E68), which no loop in C does with this compiler.

static inline void FillSmall(u8* dst, register u32 value, u32 size) {
    register u8* to = dst;
    register u32 words = size >> 2;
    register u32 bytes = size & 3;

    if (words != 0) {
        asm {
            mtctr words
        fillWord:
            stw value, 0(to)
            addi to, to, 4
            bdnz fillWord
        }
    }
    if (bytes != 0) {
        asm {
            mtctr bytes
        fillByte:
            stb value, 0(to)
            addi to, to, 1
            bdnz fillByte
        }
    }
}

// 0x80698DEC: like memset
void* NETMemSet(void* dst, register u32 value, u32 size) {
    u32 offset;
    u8* to = dst;
    u8* start = to;
    register u32 blocks;
    register u8* d;
    u32 blockSize;

    if (size == 0) {
        return start;
    }
    value = __rlwimi(value, value, 8, 16, 23);
    value = __rlwimi(value, value, 16, 0, 15);
    if (size >= 64) {
        offset = (u32)to & 31;
        if (offset != 0) {
            offset = 32 - offset;
            FillSmall(to, value, offset);
            to += offset;
            size -= offset;
        }
        d = to;
        blockSize = size & ~31;
        blocks = size >> 5;
        if (value == 0) {
            asm {
                mtctr blocks
            clearBlock:
                dcbz 0, d
                addi d, d, 32
                bdnz clearBlock
            }
        } else {
            asm {
                mtctr blocks
            fillBlock:
                dcbz 0, d
                stw value, 0(d)
                stw value, 4(d)
                stw value, 8(d)
                stw value, 12(d)
                stw value, 16(d)
                stw value, 20(d)
                stw value, 24(d)
                stw value, 28(d)
                addi d, d, 32
                bdnz fillBlock
            }
        }
        to += blockSize;
        size -= blockSize;
    }
    FillSmall(to, value, size);
    return start;
}
