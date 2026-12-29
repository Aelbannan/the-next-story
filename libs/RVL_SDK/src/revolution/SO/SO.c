#include <revolution/IPC.h>
#include <revolution/NWC24/NWC24Internal.h>
#include <revolution/OS.h>
#include <revolution/so/SOInternal.h>
#include <revolution/version.h>

#include "revoex/net_mem.h"

// Start and end of the socket library: descriptor of the IP stack, memory and error of each thread. The name of the
// file is that of the library in its version string.

#define DEFAULT_TIMEOUT 60000 // msec
#define STARTUP_RETRY_MAX 4

#define RM_INTERVAL 100  // msec between two tries to open the device
#define DHCP_INTERVAL 10 // msec between two tests of the address

// Error of the interface that makes SOStartupEx try again; it has no name in the known headers.
#define ERROR_RETRY -112

enum { NET_IOCTL_SO_STARTUP = 0x1F };

// State of the network connection
enum {
    LINK_STATUS_BUSY = -8,
    LINK_STATUS_WORKING = 1,
    LINK_STATUS_NONE = 2,
};

int NCDGetLinkStatus(void); // state of the network connection, or an error

RVL_LIB_VERSION(SO, "Jun  9 2009", "12:00:00", "0x4199_60831");

static u8 sState = SO_INTERNAL_STATE_TERMINATED;
static int sLastError = SO_SUCCESS; // where there is no thread
static u32 sFlags = 0;
static int sIsBufferAddrCheck = TRUE;
static SOSysWork sWork;

static inline void SetLastError(int error) {
    OSThread* thread = OSGetCurrentThread();

    if (thread != NULL) {
        thread->error = error;
    } else {
        sLastError = error;
    }
}

static inline int ConvertSocketError(NWC24Err error, int exResult) {
    int result = SO_EINVAL;

    switch (error) {
        case NWC24_OK:
            result = SO_SUCCESS;
            break;
        case NWC24_ERR_MUTEX:
        case NWC24_ERR_NOT_FOUND:
            result = SO_ENOLINK;
            break;
        case NWC24_ERR_FAILED:
        case NWC24_ERR_CONFIG_NETWORK:
            result = exResult;
            break;
        case NWC24_ERR_FATAL:
            result = SO_EFATAL;
            break;
        case NWC24_ERR_INPROGRESS:
            result = SO_EINPROGRESS;
            break;
    }

    return result;
}

int SOInit(const SOLibraryConfig* config) {
    int result = SO_SUCCESS;
    BOOL enabled = OSDisableInterrupts();

    if (!(sFlags & 1)) {
        OSRegisterVersion(__SOVersion);
        sFlags |= 1;
    }

    switch (sState) {
        case SO_INTERNAL_STATE_READY:
        case SO_INTERNAL_STATE_ACTIVE:
            result = SO_EALREADY;
            break;
        case SO_INTERNAL_STATE_TERMINATED:
        default:
            if (config == NULL || config->alloc == NULL || config->free == NULL) {
                result = SO_EINVAL;
                break;
            }

            NETMemSet(&sWork, 0, sizeof(sWork));
            sWork.allocFunc = config->alloc;
            sWork.freeFunc = config->free;
            sWork.allocCount = 0;
            sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
            sWork.rmFd = -1;
            sWork.hostBuffer = SOiAlloc(SO_MEM_HOST, SOi_HOST_BUFFER_SIZE);
            if (sWork.hostBuffer == NULL) {
                result = SO_ENOMEM;
            }
            if (sWork.hostBuffer != NULL) {
                sState = SO_INTERNAL_STATE_READY;
            }
            break;
    }

    SetLastError(result);
    OSRestoreInterrupts(enabled);
    return result;
}

int SOFinish(void) {
    int result = SO_SUCCESS;
    BOOL enabled = OSDisableInterrupts();

    switch (sState) {
        case SO_INTERNAL_STATE_TERMINATED:
            result = SO_EALREADY;
            break;
        case SO_INTERNAL_STATE_READY:
            if (sWork.rmState > SO_INTERNAL_RM_STATE_CLOSED) {
                result = SO_EBUSY;
            } else if (sWork.allocCount > 1) {
                result = SO_EAGAIN;
            } else {
                sState = SO_INTERNAL_STATE_TERMINATED;
                SOiFree(SO_MEM_HOST, sWork.hostBuffer, SOi_HOST_BUFFER_SIZE);
            }
            break;
        case SO_INTERNAL_STATE_ACTIVE:
            result = SO_EINPROGRESS;
            break;
    }

    SetLastError(result);
    OSRestoreInterrupts(enabled);
    return result;
}

int SOStartup(void) {
    return SOStartupEx(DEFAULT_TIMEOUT);
}

static inline int OpenRm(s64 limit) {
    int result;
    int exResult;
    int linkStatus;
    NWC24Err error;

    while (TRUE) {
        linkStatus = NCDGetLinkStatus();
        if (linkStatus != LINK_STATUS_BUSY && linkStatus != LINK_STATUS_WORKING) {
            break;
        }
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)RM_INTERVAL));
        if (limit != 0 && limit < __OSGetSystemTime()) {
            if (linkStatus == LINK_STATUS_WORKING) {
                return SO_ERR_LINK_UP_TIMEOUT;
            }
            return SO_EFATAL;
        }
    }
    if (linkStatus < 0) {
        return SO_EFATAL;
    }
    if (linkStatus == LINK_STATUS_NONE) {
        return SO_ENOENT;
    }

    while (TRUE) {
        sWork.rmFd = IOS_Open(SOi_IP_DEVICE, IPC_OPEN_NONE);
        if (sWork.rmFd != IPC_RESULT_NOEXISTS_INTERNAL) {
            break;
        }
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)RM_INTERVAL));
        if (limit != 0 && limit < __OSGetSystemTime()) {
            return SO_EFATAL;
        }
    }
    if (sWork.rmFd < 0) {
        return SO_EFATAL;
    }

    result = SO_SUCCESS;
    exResult = 0;
    while (TRUE) {
        error = NWC24iStartupSocket((NWC24Err*)&exResult);
        if (error != NWC24_ERR_INPROGRESS) {
            break;
        }
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)RM_INTERVAL));
        if (limit != 0 && limit < __OSGetSystemTime()) {
            result = SO_EFATAL;
            break;
        }
    }
    if (result == SO_SUCCESS) {
        result = ConvertSocketError(error, exResult);
    }
    if (result != SO_SUCCESS) {
        if (IOS_Close(sWork.rmFd) < 0) {
            result = SO_EFATAL;
        } else {
            sWork.rmFd = -1;
        }
    }

    return result;
}

int SOStartupEx(int timeout) {
    int result;
    s64 limit = 0;
    int retry;
    s64 rest;
    BOOL enabled;

    if (timeout != 0) {
        limit = __OSGetSystemTime() + OS_MSEC_TO_TICKS(timeout);
    }

    retry = STARTUP_RETRY_MAX;
    do {
        enabled = OSDisableInterrupts();

        switch (sState) {
            case SO_INTERNAL_STATE_TERMINATED:
            default:
                result = SO_ENETRESET;
                break;
            case SO_INTERNAL_STATE_ACTIVE:
                result = SO_EALREADY;
                break;
            case SO_INTERNAL_STATE_READY:
                if (sWork.rmState > SO_INTERNAL_RM_STATE_CLOSED) {
                    result = SO_EBUSY;
                    break;
                }
                if (OSGetCurrentThread() == NULL) {
                    result = SO_EFATAL;
                    break;
                }

                sWork.rmState = SO_INTERNAL_RM_STATE_WORKING;
                OSRestoreInterrupts(enabled);
                result = OpenRm(limit);
                enabled = OSDisableInterrupts();

                if (result == SO_SUCCESS) {
                    sState = SO_INTERNAL_STATE_ACTIVE;
                    sWork.rmState = SO_INTERNAL_RM_STATE_OPENED;
                } else {
                    sState = SO_INTERNAL_STATE_READY;
                    if (result != SO_EFATAL) {
                        sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
                    }
                }
                break;
        }

        SetLastError(result);
        OSRestoreInterrupts(enabled);

        if (result == SO_SUCCESS) {
            rest = limit != 0 ? limit - __OSGetSystemTime() : 0;
            if (limit != 0 && rest <= 0) {
                result = SO_ETIMEDOUT;
            } else {
                result = SOiWaitForDHCPEx(OS_TICKS_TO_MSEC(rest));
            }
            if (result != SO_SUCCESS) {
                SOCleanup();
            }
        }

        SetLastError(result);
    } while (result == ERROR_RETRY && --retry >= 0);

    return result;
}

int SOCleanup(void) {
    int result;
    NWC24Err error;
    BOOL enabled = OSDisableInterrupts();
    int exResult = 0;

    switch (sState) {
        case SO_INTERNAL_STATE_TERMINATED:
        default:
            result = SO_ENETRESET;
            break;
        case SO_INTERNAL_STATE_READY:
            result = SO_EALREADY;
            break;
        case SO_INTERNAL_STATE_ACTIVE:
            if (sWork.rmState < SO_INTERNAL_RM_STATE_OPENED) {
                result = SO_EBUSY;
                break;
            }
            if (OSGetCurrentThread() == NULL) {
                result = SO_EFATAL;
                break;
            }

            sWork.rmState = SO_INTERNAL_RM_STATE_WORKING;
            OSRestoreInterrupts(enabled);

            error = NWC24iCleanupSocket((NWC24Err*)&exResult);
            result = ConvertSocketError(error, exResult);
            if (result == SO_SUCCESS) {
                if (IOS_Close(sWork.rmFd) < 0) {
                    result = SO_EFATAL;
                } else {
                    sWork.rmFd = -1;
                }
            }

            enabled = OSDisableInterrupts();
            if (result == SO_SUCCESS) {
                sState = SO_INTERNAL_STATE_READY;
                sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
            } else if (result != SO_EFATAL) {
                sState = SO_INTERNAL_STATE_ACTIVE;
                sWork.rmState = SO_INTERNAL_RM_STATE_OPENED;
            }
            break;
    }

    SetLastError(result);
    OSRestoreInterrupts(enabled);
    return result;
}

SOSysWork* SOiGetSysWork(void) {
    return &sWork;
}

int SOiIsBufferAddrCheck(void) {
    return sIsBufferAddrCheck;
}

int SOiIsInitialized(void) {
    int result = FALSE;
    BOOL enabled = OSDisableInterrupts();

    switch (sState) {
        case SO_INTERNAL_STATE_READY:
        case SO_INTERNAL_STATE_ACTIVE:
            result = TRUE;
            break;
    }

    OSRestoreInterrupts(enabled);
    return result;
}

void* SOiAlloc(u32 name, s32 size) {
    void* ptr;
    u32 addr;

    if (size > 0 && sWork.allocFunc != NULL) {
        ptr = sWork.allocFunc(name, size);
        if (ptr != NULL) {
            sWork.allocCount++;
            if (sIsBufferAddrCheck) {
                addr = SOi_PHYSICAL_ADDR(ptr);
                if (!SOi_IS_MEM2(addr)) {
                    SOiFree(name, ptr, size);
                    ptr = NULL;
                }
            }
        }
        return ptr;
    }

    return NULL;
}

void SOiFree(u32 name, void* ptr, s32 size) {
    if (ptr != NULL && sWork.freeFunc != NULL) {
        sWork.allocCount--;
        sWork.freeFunc(name, ptr, size);
    }
}

int SOiPrepare(const char* funcName, s32* rmFd) {
    int result = SO_SUCCESS;
    BOOL enabled = OSDisableInterrupts();

    switch (sState) {
        case SO_INTERNAL_STATE_TERMINATED:
            result = SO_ENETRESET;
            break;
        case SO_INTERNAL_STATE_READY:
        default:
            result = SO_EINVAL;
            break;
        case SO_INTERNAL_STATE_ACTIVE:
            if (sWork.rmState < SO_INTERNAL_RM_STATE_OPENED) {
                result = SO_EBUSY;
            } else if (OSGetCurrentThread() == NULL) {
                result = SO_EFATAL;
            } else {
                *rmFd = sWork.rmFd;
            }
            break;
    }

    if (result != SO_SUCCESS) {
        SetLastError(result);
    }
    OSRestoreInterrupts(enabled);
    return result;
}

int SOiConclude(const char* funcName, int result) {
    BOOL enabled = OSDisableInterrupts();

    SetLastError(result);
    OSRestoreInterrupts(enabled);
    return result;
}

int SOiPrepareTempRm(const char* funcName, s32* rmFd, int* isTempRm) {
    int result = SO_SUCCESS;
    BOOL enabled = OSDisableInterrupts();
    NWC24Err error;

    switch (sState) {
        case SO_INTERNAL_STATE_TERMINATED:
            result = SO_ENETRESET;
            break;
        case SO_INTERNAL_STATE_READY:
        default:
            if (sWork.rmState > SO_INTERNAL_RM_STATE_CLOSED) {
                result = SO_EBUSY;
                break;
            }
            if (OSGetCurrentThread() == NULL) {
                result = SO_EFATAL;
                break;
            }

            sWork.rmState = SO_INTERNAL_RM_STATE_WORKING;
            OSRestoreInterrupts(enabled);

            sWork.rmFd = IOS_Open(SOi_IP_DEVICE, IPC_OPEN_NONE);
            if (sWork.rmFd < 0) {
                enabled = OSDisableInterrupts();
                if (sWork.rmFd == IPC_RESULT_NOEXISTS_INTERNAL) {
                    sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
                    result = SO_EINPROGRESS;
                } else {
                    result = SO_EFATAL;
                }
                break;
            }
            *rmFd = sWork.rmFd;

            error = NWC24iLockSocket();
            if (error == NWC24_OK) {
                switch (NCDGetLinkStatus()) {
                    case 3:
                    case 4:
                    case 5:
                        result = IOS_Ioctl(sWork.rmFd, NET_IOCTL_SO_STARTUP, NULL, 0, NULL, 0);
                        if (result == SO_SUCCESS) {
                            *isTempRm = TRUE;
                        } else {
                            result = SOiConcludeTempRm(funcName, result, TRUE);
                        }
                        break;
                    case LINK_STATUS_BUSY:
                        result = SOiConcludeTempRm(funcName, SO_EINPROGRESS, TRUE);
                        break;
                    case -1:
                    case -2:
                        result = SOiConcludeTempRm(funcName, SO_EFATAL, TRUE);
                        break;
                    default:
                        result = SOiConcludeTempRm(funcName, SO_ENOLINK, TRUE);
                        break;
                }
                enabled = OSDisableInterrupts();
            } else {
                switch (error) {
                    case NWC24_ERR_INPROGRESS:
                        result = SO_EINPROGRESS;
                        break;
                    case NWC24_ERR_FAILED:
                        result = SO_ENETRESET;
                        break;
                    case NWC24_ERR_DONE:
                        result = SO_ENOLINK;
                        break;
                    case NWC24_ERR_MUTEX:
                    case NWC24_ERR_FATAL:
                    default:
                        result = SO_EFATAL;
                        break;
                }
                if (IOS_Close(sWork.rmFd) < 0) {
                    result = SO_EFATAL;
                }
                enabled = OSDisableInterrupts();
                if (result != SO_EFATAL) {
                    sWork.rmFd = -1;
                    sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
                }
            }
            break;
        case SO_INTERNAL_STATE_ACTIVE:
            if (sWork.rmState < SO_INTERNAL_RM_STATE_OPENED) {
                result = SO_EBUSY;
            } else if (OSGetCurrentThread() == NULL) {
                result = SO_EFATAL;
            } else {
                *isTempRm = FALSE;
                *rmFd = sWork.rmFd;
            }
            break;
    }

    if (result != SO_SUCCESS) {
        SetLastError(result);
    }
    OSRestoreInterrupts(enabled);
    return result;
}

int SOiConcludeTempRm(const char* funcName, int result, int isTempRm) {
    BOOL enabled;

    if (isTempRm == TRUE) {
        switch (NWC24iUnlockSocket()) {
            case NWC24_OK:
                break;
            case NWC24_ERR_INPROGRESS:
                result = SO_EINPROGRESS;
                break;
            case NWC24_ERR_FATAL:
            default:
                result = SO_EFATAL;
                break;
        }
        if (IOS_Close(sWork.rmFd) < 0) {
            result = SO_EFATAL;
        }
        enabled = OSDisableInterrupts();
        if (result != SO_EFATAL) {
            sWork.rmFd = -1;
            sWork.rmState = SO_INTERNAL_RM_STATE_CLOSED;
        }
    } else {
        enabled = OSDisableInterrupts();
    }

    SetLastError(result);
    OSRestoreInterrupts(enabled);
    return result;
}

int SOiWaitForDHCPEx(int timeout) {
    int result = SO_SUCCESS;
    s64 limit = 0;
    int error;
    int value;
    int size;

    if (timeout != 0) {
        limit = __OSGetSystemTime() + OS_MSEC_TO_TICKS(timeout);
    }

    while (TRUE) {
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)DHCP_INTERVAL));

        size = sizeof(value);
        error = SOGetInterfaceOpt(NULL, SO_SOL_CONFIG, SO_CONFIG_ERROR, &value, &size);
        if (error != SO_SUCCESS) {
            result = error;
            break;
        }
        if (error == SO_SUCCESS && value != 0) {
            result = value;
            break;
        }
        if (SOGetHostID() != 0) {
            break;
        }
        if (limit != 0 && limit < __OSGetSystemTime()) {
            result = SO_ETIMEDOUT;
            break;
        }
    }

    return result;
}
