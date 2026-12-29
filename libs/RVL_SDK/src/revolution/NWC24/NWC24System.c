#include <revolution/NWC24.h>
#include <revolution/NWC24/NWC24Internal.h>
#include <revolution/NWC24/NWC24Manage.h>
#include <revolution/OS.h>
#include <revolution/SC.h>

#define NWC24_SHUTDOWN_PRIORITY 110
#define NWC24_SHUTDOWN_RETRY_MAX 5

enum {
    NWC24_IOCTL_REQUEST_SHUTDOWN = 40,
};

typedef struct CommonBuffer {
    u32 event; // at 0x0
    u8 padding[32 - 0x4];
} CommonBuffer;

typedef struct CommonResult {
    s32 result; // at 0x0
    u8 padding[32 - 0x4];
} CommonResult;

static s32 nwc24ShtFd = -1;
static s32 nwc24ShtRetryRest = 0;

static OSShutdownFunctionInfo nwc24ShtFuncInfo ALIGN(32);
static CommonBuffer nwc24ShtBuffer ALIGN(32);
static CommonResult nwc24ShtResult ALIGN(32);

static void InitIdleLEDMode(void) {
    SCIdleModeInfo mode;
    u32 status;

    do {
        status = SCCheckStatus();

        if (status == SC_STATUS_FATAL) {
            return;
        }
    } while (status == SC_STATUS_BUSY);

    SCGetIdleMode(&mode);
    __OSSetIdleLEDMode(mode.slotLight);
}

NWC24Err NWC24iPrepareShutdown(void) {
    NWC24Err result = NWC24_OK;

    NWC24iRegister();

    nwc24ShtFuncInfo.func = NWC24Shutdown;
    nwc24ShtFuncInfo.prio = NWC24_SHUTDOWN_PRIORITY;
    OSRegisterShutdownFunction(&nwc24ShtFuncInfo);

    if (nwc24ShtFd < 0) {
        result = NWC24_OPEN_DEVICE(NWC24i_SCHEDULER_DEVICE, &nwc24ShtFd,
                                   IPC_OPEN_READ);
    }

    nwc24ShtRetryRest = NWC24_SHUTDOWN_RETRY_MAX;
    InitIdleLEDMode();

    if (OSGetAppType() == OS_APP_TYPE_IPL) {
        NWC24iSetScriptMode(1);
    }

    return result;
}

NWC24Err NWC24iRequestShutdown(u32 event, s32* resultOut) {
    nwc24ShtBuffer.event = event;

    return NWC24_IOCTL_DEVICE_ASYNC(
        nwc24ShtFd, NWC24_IOCTL_REQUEST_SHUTDOWN,
        &nwc24ShtBuffer, sizeof(CommonBuffer),
        &nwc24ShtResult, sizeof(CommonResult), resultOut);
}

BOOL NWC24Shutdown(BOOL final, u32 event) {
    static BOOL requested = FALSE;
    static s32 result = 0;

    if (final) {
        return TRUE;
    }

    if (requested) {
        if (NWC24iIsAsyncRequestPending()) {
            return FALSE;
        }

        if (result >= 0) {
            return TRUE;
        }

        if (nwc24ShtRetryRest > 0) {
            requested = FALSE;
            nwc24ShtRetryRest--;
        } else {
            return TRUE;
        }
    } else if (NWC24iRequestShutdown(event, &result) >= 0) {
        requested = TRUE;
    }

    return FALSE;
}
