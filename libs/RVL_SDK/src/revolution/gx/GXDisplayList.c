#include <revolution/GX.h>

void GXCallDisplayList(void* list, u32 size) {
    if (gxdt->gxDirtyFlags != 0) {
        __GXSetDirtyState();
    }

    if (gxdt->vNumNotBpSentNot == 0) {
        __GXSendFlushPrim();
    }

    WGPIPE.c = GX_FIFO_CMD_CALL_DL;
    WGPIPE.p = list;
    WGPIPE.i = size;
}
