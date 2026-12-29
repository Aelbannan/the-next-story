#ifndef RVL_SDK_GX_DISPLAY_LIST_H
#define RVL_SDK_GX_DISPLAY_LIST_H
#include <types.h>

#include <revolution/gx/GXHardware.h>
#ifdef __cplusplus
extern "C" {
#endif

void GXBeginDisplayList(void* list, u32 size);
u32 GXEndDisplayList(void);
void GXCallDisplayList(void* list, u32 size);

static void GXFastCallDisplayList(void* list, u32 size) {
#ifdef __MWERKS__
    WGPIPE.c = GX_FIFO_CMD_CALL_DL;
    WGPIPE.p = list;
    WGPIPE.ui = size;
#else
    // The command has a 32-bit address, which cannot reach host memory
    GXCallDisplayList(list, size);
#endif
}

#ifdef __cplusplus
}
#endif
#endif
