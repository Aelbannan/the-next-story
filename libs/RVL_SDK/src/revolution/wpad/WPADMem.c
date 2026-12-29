#include <revolution/OS.h>
#include <revolution/WPAD.h>
#include <revolution/WPAD/WPADInternal.h>

void WPADiClearMemBlock(s32 chan) {
    WPADMemBlock* block = &__rvl_p_wpadcb[chan]->memBlock;

    block->busy = FALSE;
    block->data = NULL;
    block->len = 0;
    block->addr = 0;
    block->cb = NULL;
}

s32 WPADWriteExtReg(s32 chan, const void* pData, u16 len, s32 type, u16 addr,
                    WPADCallback pCallback) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL handshakeFinished;
    s32 status;
    BOOL enabled = OSDisableInterrupts();

    status = p->status;
    handshakeFinished = p->handshakeFinished;
    OSRestoreInterrupts(enabled);

    if (status != WPAD_ERR_NO_CONTROLLER) {
        if (!handshakeFinished) {
            status = WPAD_ERR_COMMUNICATION_ERROR;
        } else {
            if (WPADiSendWriteData(
                    &p->stdCmdQueue, pData, len,
                    0x04000000 | (((u8)type << 16) | (addr & 0xFFFF)),
                    pCallback)) {
                status = WPAD_ERR_OK;
            } else {
                status = WPAD_ERR_COMMUNICATION_ERROR;
            }
        }
    }

    if (status != WPAD_ERR_OK && pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}
