#include <revolution/NWC24.h>
#include <revolution/NWC24/NWC24Internal.h>
#include <revolution/OS.h>
#include <revolution/SC.h>

#define NWC24_TIME_DEVICE "/dev/net/kd/time"

#define NWC24_SHUTDOWN_PRIORITY 110
#define NWC24_SHUTDOWN_RETRY_MAX 5

enum {
    NWC24_IOCTL_SUSPEND_SCHEDULER = 1,
    NWC24_IOCTL_RESUME_SCHEDULER = 3,
    NWC24_IOCTL_SET_RTC_COUNTER = 23,
    NWC24_IOCTL_REQUEST_SHUTDOWN = 40,
};

typedef struct CommonBuffer {
    u32 words[2]; // at 0x0
    u8 padding[32 - 0x8];
} CommonBuffer;

typedef struct CommonResult {
    s32 result; // at 0x0
    u8 padding[32 - 0x4];
} CommonResult;

static s32 nwc24ShtFd = -1;
static s32 nwc24ShtRetryRest = 0;

static OSShutdownFunctionInfo nwc24ShtFuncInfo;
static CommonBuffer nwc24CommonBuffer ALIGN(32);
static CommonResult nwc24CommonResult ALIGN(32);

// Forward declarations
static BOOL NWC24Shutdown_(BOOL final, u32 event);
static NWC24Err NWC24iSetRtcCounter_(u32 rtc, u32 flags);

void __OSInitNet(void) {
    s32 error;
    OSIOSRev rev;

    __OSGetIOSRev(&rev);

    if (rev.idLo <= 4 || rev.idLo == 9) {
        return;
    }

    error = NWC24iPrepareShutdown();
    if (error != 0) {
        if (error < 0) {
            OSReport("Failed to register network shutdown function. %d\n", error);
        }
        error = NWC24SuspendScheduler();
        if (error < 0) {
            OSReport("Failed to suspend the WiiConnect24 scheduler. %d\n", error);
        }
    }

    if (!__OSInIPL) {
        error = NWC24iSynchronizeRtcCounter(FALSE);
        if (error != 0) {
            OSReport("Failed to synchronize time with network resource managers. %d\n", error);
        }
    }
}

// The next seven functions were removed by the linker: weak versions for programs without the NWC24
// library, which replaces them here (0x806A1564 to 0x806A2444). Reconstructed from the names, the two
// devices and the message that this file still has at 0x807A9AE0, in their order, and from the functions
// of the library; the bodies are not proven.
DECL_WEAK NWC24Err NWC24iPrepareShutdown(void) {
    NWC24Err result = NWC24_OK;

    nwc24ShtFuncInfo.func = NWC24Shutdown_;
    nwc24ShtFuncInfo.prio = NWC24_SHUTDOWN_PRIORITY;
    OSRegisterShutdownFunction(&nwc24ShtFuncInfo);

    if (nwc24ShtFd < 0) {
        result = NWC24_OPEN_DEVICE(NWC24i_SCHEDULER_DEVICE, &nwc24ShtFd, IPC_OPEN_READ);
    }

    nwc24ShtRetryRest = NWC24_SHUTDOWN_RETRY_MAX;
    return result;
}

DECL_WEAK s32 NWC24SuspendScheduler(void) {
    s32 fd;
    NWC24Err result;
    NWC24Err close;

    result = NWC24_OPEN_DEVICE(NWC24i_SCHEDULER_DEVICE, &fd, IPC_OPEN_NONE);

    if (result >= 0) {
        result = NWC24_IOCTL_DEVICE(fd, NWC24_IOCTL_SUSPEND_SCHEDULER, NULL, 0,
                                    &nwc24CommonResult, sizeof(CommonResult));
        if (result >= 0) {
            result = nwc24CommonResult.result;
        }

        close = NWC24_CLOSE_DEVICE(fd);
        if (close < 0) {
            result = close;
        }
    }

    return result;
}

DECL_WEAK s32 NWC24ResumeScheduler(void) {
    s32 fd;
    NWC24Err result;
    NWC24Err close;

    result = NWC24_OPEN_DEVICE(NWC24i_SCHEDULER_DEVICE, &fd, IPC_OPEN_NONE);

    if (result >= 0) {
        result = NWC24_IOCTL_DEVICE(fd, NWC24_IOCTL_RESUME_SCHEDULER, NULL, 0,
                                    &nwc24CommonResult, sizeof(CommonResult));
        if (result >= 0) {
            result = nwc24CommonResult.result;
        }

        close = NWC24_CLOSE_DEVICE(fd);
        if (close < 0) {
            result = close;
        }
    }

    return result;
}

DECL_WEAK NWC24Err NWC24iRequestShutdown(u32 event, s32* resultOut) {
    nwc24CommonBuffer.words[0] = event;

    return NWC24_IOCTL_DEVICE_ASYNC(nwc24ShtFd, NWC24_IOCTL_REQUEST_SHUTDOWN,
                                    &nwc24CommonBuffer, sizeof(CommonBuffer),
                                    &nwc24CommonResult, sizeof(CommonResult), resultOut);
}

static BOOL NWC24Shutdown_(BOOL final, u32 event) {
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
            OSReport("NWC24Shutdown_: Give up!\n");
            return TRUE;
        }
    } else if (NWC24iRequestShutdown(event, &result) >= 0) {
        requested = TRUE;
    }

    return FALSE;
}

DECL_WEAK NWC24Err NWC24iSynchronizeRtcCounter(BOOL forceSave) {
    u32 status;

    do {
        status = SCCheckStatus();

        if (status == SC_STATUS_FATAL) {
            return NWC24_ERR_FATAL;
        }
    } while (status != SC_STATUS_OK);

    return NWC24iSetRtcCounter_(OS_TICKS_TO_SEC(OSGetTime()) - SCGetCounterBias(), forceSave ? 1 : 0);
}

static NWC24Err NWC24iSetRtcCounter_(u32 rtc, u32 flags) {
    s32 fd;
    NWC24Err result;
    NWC24Err close;

    result = NWC24_OPEN_DEVICE(NWC24_TIME_DEVICE, &fd, IPC_OPEN_NONE);

    if (result >= 0) {
        nwc24CommonBuffer.words[0] = rtc;
        nwc24CommonBuffer.words[1] = flags;

        result = NWC24_IOCTL_DEVICE(fd, NWC24_IOCTL_SET_RTC_COUNTER,
                                    &nwc24CommonBuffer, sizeof(CommonBuffer),
                                    &nwc24CommonResult, sizeof(CommonResult));
        if (result >= 0) {
            result = nwc24CommonResult.result;
        }

        close = NWC24_CLOSE_DEVICE(fd);
        if (close < 0) {
            result = close;
        }
    }

    return result;
}
