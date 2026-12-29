// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// Mutex and thread of the NHTTP library. The file name stands in its assertion.

// 0x8069A9B8
void NHTTPi_InitMutexInfo(NHTTPMutexInfo* info) {
    info->initialized = FALSE;
}

// 0x8069A9C4
void NHTTPi_initLockReqList(NHTTPMutexInfo* info) {
    if (!info->initialized) {
        OSInitMutex(&info->mutex);
        info->initialized = TRUE;
    }
}

// 0x8069AA04
void NHTTPi_exitLockReqList(void) {}

// 0x8069AA08
void NHTTPi_lockReqList(NHTTPMutexInfo* info) {
    OSLockMutex(&info->mutex);
}

// 0x8069AA0C
void NHTTPi_unlockReqList(NHTTPMutexInfo* info) {
    OSUnlockMutex(&info->mutex);
}

// 0x8069AA10
BOOL NHTTPi_createCommThread(NHTTPThreadInfo* info, int priority, u8* stack) {
    if (!NHTTPi_IsCreateCommThreadMessageQueue(info)) {
        OSInitMessageQueue(&info->messageQueue, info->messages, 3);
        NHTTPi_IsCreateCommThreadMessageQueueOn(info);
    }
    OSCreateThread(&info->thread, NHTTPi_CommThreadProc, NULL, stack + 0x2000, 0x2000, priority, 0);
    OSResumeThread(&info->thread);
    return TRUE;
}

// 0x8069AAA4
void NHTTPi_destroyCommThread(NHTTPThreadInfo* info, NHTTPBgnEndInfo* bgnEndInfo) {
    bgnEndInfo->isQuitting = TRUE;
    OSSendMessage(&info->messageQueue, NULL, 0);
    OSJoinThread(&info->thread, NULL);
}

// 0x8069AAEC
void NHTTPi_idleCommThread(NHTTPThreadInfo* info) {
    OSMessage message;

    OSReceiveMessage(&info->messageQueue, &message, OS_MSG_BLOCKING);
}

// 0x8069AB14
void NHTTPi_kickCommThread(NHTTPThreadInfo* info) {
    OSSendMessage(&info->messageQueue, NULL, 0);
}

// 0x8069AB20
void NHTTPi_CheckCurrentThread(NHTTPThreadInfo* info, BOOL isOtherThread) {
    OSThread* current = OSGetCurrentThread();
    OSThread* thread = &info->thread;

    if (current != NULL) {
        if ((!isOtherThread && current != thread) || (isOtherThread && current == thread)) {
            OSReport("%s:illegal thread\n", __FUNCTION__);
            OSPanic("NHTTP_os_RVL.c", 223, "halt\n");
        }
    }
}

// 0x8069ABB8
void* NHTTPi_CommThreadProc(void* arg) {
    NHTTPi_CommThreadProcMain();
    return NULL;
}
