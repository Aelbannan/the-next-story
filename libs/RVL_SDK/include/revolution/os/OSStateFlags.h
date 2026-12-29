#ifndef RVL_SDK_OS_STATE_FLAGS_H
#define RVL_SDK_OS_STATE_FLAGS_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

// Named as in the public decompilation github.com/ACreTeam/cf-decomp
typedef struct OSStateFlags {
    u32 checksum;    // at 0x0
    u8 lastAppType;  // at 0x4
    u8 shutdownType; // at 0x5
    u8 discState;    // at 0x6
    u8 menuMode;     // at 0x7
    u8 padding[24];  // at 0x8
} OSStateFlags;

BOOL __OSWriteStateFlags(const OSStateFlags* state);
BOOL __OSReadStateFlags(OSStateFlags* state);

#ifdef __cplusplus
}
#endif
#endif
