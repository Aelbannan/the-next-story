// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "ncdsystem.h"

#include "tns/wfc.h"

#include <revolution/IPC.h>
#include <revolution/OS.h>
#include <string.h>

#define NCD_IPC_HEAP_SIZE 0x1B60

// Flags of a profile
#define NCD_PROFILE_WIRED 0x01
#define NCD_PROFILE_DHCP 0x06
#define NCD_PROFILE_PROXY 0x10
#define NCD_PROFILE_ENABLED 0x80

// Requests to the driver
enum {
    NCD_IOCTL_READ_CONFIG = 3,
    NCD_IOCTL_WRITE_CONFIG = 4,
    NCD_IOCTL_READ_CONFIG2 = 5,
    NCD_IOCTL_WRITE_CONFIG2 = 6,
    NCD_IOCTL_GET_LINK_STATUS = 7,
    NCD_IOCTL_GET_MAC_ADDRESS = 8
};

// 0x91C bytes
typedef struct NCDProfile {
    u8 flags;                   // +0x000, NCD_PROFILE_
    u8 reserved[3];
    NCDIpProfile ip;            // +0x004
    NCDIpAdjustProfile adjust;  // +0x018
    NCDProxyProfile proxy;      // +0x024
    NCDNetifConfig netif;       // +0x7C0
} NCDProfile;

// 0x1B5C bytes, the settings of the console
typedef struct NCDConfig {
    u32 version;                           // +0x0
    u8 selectedMedia;                      // +0x4
    u8 nwc24Permission;                    // +0x5
    u8 linkTimeout;                        // +0x6
    u8 reserved[1];
    NCDProfile profiles[NCD_MAX_PROFILE];  // +0x8
} NCDConfig;

static s32 ExecConfigCommand(const char* name, NCDConfig* config, s32 request);
static void LockRight(void);

static u32 ncdInitialized = 0;
static NCDConfig* ncdCommonBuffer = NULL;

char __NCDVersion[] = "<< RVL_SDK - NCD \trelease build: Jun  9 2009 11:59:48 (0x4199_60831) >>";
char* s_ncdVersion = __NCDVersion;

ALIGN(32) static OSMutex ncdMutex = {0};
ALIGN(32) static s32 ncdCommonResult[8] = {0};       // result and number of the current profile
ALIGN(32) static IPCIOVector ncdCommonVector[4] = {0};

s32 NCDGetCurrentIfConfig(NCDIfConfig* config) {
    s32 result = NCD_RESULT_SUCCESS;
    NCDConfig* current;
    s32 index;

    if (config == (NCDIfConfig*)NULL) {
        return NCD_RESULT_INVALID_ARGUMENT;
    }
    if (tnsWfcIsActive()) {  // the computer cares for the network itself, so it looks like a cable
        memset(config, 0, sizeof(*config));
        config->selectedMedia = NCD_MEDIA_WIRED;
        return NCD_RESULT_SUCCESS;
    }
    LockRight();
    result = ExecConfigCommand("NCDGetCurrentIfConfig", NULL, NCD_IOCTL_READ_CONFIG);
    if (result == NCD_RESULT_SUCCESS) {
        current = ncdCommonBuffer;
        index = ncdCommonResult[1];
        if (index < 0 || index >= NCD_MAX_PROFILE) {
            result = NCD_RESULT_NO_PROFILE;
        } else {
            if (current->profiles[index].flags & NCD_PROFILE_WIRED) {
                config->selectedMedia = NCD_MEDIA_WIRED;
                memcpy(&config->netif.wired, &current->profiles[index].netif.wired, sizeof(NCDWiredProfile));
            } else {
                config->selectedMedia = NCD_MEDIA_WIRELESS;
                memcpy(&config->netif.wireless, &current->profiles[index].netif.wireless,
                       sizeof(NCDWirelessProfile));
            }
            config->linkTimeout = current->linkTimeout;
        }
    }
    OSUnlockMutex(&ncdMutex);
    return result;
}

s32 NCDGetCurrentIpConfig(NCDIpConfig* config) {
    s32 result = NCD_RESULT_SUCCESS;
    NCDConfig* current;
    s32 index;

    if (config == (NCDIpConfig*)NULL) {
        return NCD_RESULT_INVALID_ARGUMENT;
    }
    if (tnsWfcIsActive()) {
        memset(config, 0, sizeof(*config));
        config->useDhcp = TRUE;
        return NCD_RESULT_SUCCESS;
    }
    LockRight();
    result = ExecConfigCommand("NCDGetCurrentIpConfig", NULL, NCD_IOCTL_READ_CONFIG);
    if (result == NCD_RESULT_SUCCESS) {
        current = ncdCommonBuffer;
        index = ncdCommonResult[1];
        if (index < 0 || index >= NCD_MAX_PROFILE) {
            result = NCD_RESULT_NO_PROFILE;
        } else {
            memcpy(&config->adjust, &current->profiles[index].adjust, sizeof(NCDIpAdjustProfile));
            if (current->profiles[index].flags & NCD_PROFILE_DHCP) {
                config->useDhcp = TRUE;
                memcpy(&config->ip, &current->profiles[index].ip, sizeof(NCDIpProfile));
            } else {
                config->useDhcp = FALSE;
                memcpy(&config->ip, &current->profiles[index].ip, sizeof(NCDIpProfile));
            }
            if (current->profiles[index].flags & NCD_PROFILE_PROXY) {
                config->useProxy = TRUE;
                memcpy(&config->proxy, &current->profiles[index].proxy, sizeof(NCDProxyProfile));
            } else {
                config->useProxy = FALSE;
                memset(&config->proxy, 0, sizeof(NCDProxyProfile));
            }
        }
    }
    OSUnlockMutex(&ncdMutex);
    return result;
}

s32 NCDGetLinkStatus(void) {
    s32 result;
    s32 fd;

    if (OSGetCurrentThread() == NULL) {
        return NCD_RESULT_NO_THREAD;
    }
    LockRight();
    fd = IOS_Open("/dev/net/ncd/manage", IPC_OPEN_NONE);
    if (fd < 0) {
        if (fd == IPC_RESULT_NOEXISTS_INTERNAL) {
            result = NCD_RESULT_NO_DEVICE;
        } else {
            result = NCD_RESULT_IPC_ERROR;
        }
    } else {
        ncdCommonVector[0].base = ncdCommonResult;
        ncdCommonVector[0].length = sizeof(ncdCommonResult);
        if (IOS_Ioctlv(fd, NCD_IOCTL_GET_LINK_STATUS, 0, 1, ncdCommonVector) < 0) {
            result = NCD_RESULT_IPC_ERROR;
        } else {
            result = ncdCommonResult[0];
            if (result == NCD_RESULT_SUCCESS) {
                result = ncdCommonResult[1] >= 0 ? ncdCommonResult[1] : NCD_RESULT_FAILURE;
            }
        }
        if (IOS_Close(fd) < 0) {
            result = NCD_RESULT_FAILURE;
        }
    }
    OSUnlockMutex(&ncdMutex);
    return result;
}

s32 NCDiGetWirelessMacAddress(u8* address) {
    s32 result = NCD_RESULT_SUCCESS;
    s32 fd;

    if (address == (u8*)NULL) {
        return NCD_RESULT_INVALID_ARGUMENT;
    }
    if (tnsWfcIsActive()) {
        tnsWfcGetMacAddress(address);
        return NCD_RESULT_SUCCESS;
    }
    if (OSGetCurrentThread() == NULL) {
        return NCD_RESULT_NO_THREAD;
    }
    LockRight();
    fd = IOS_Open("/dev/net/ncd/manage", IPC_OPEN_NONE);
    if (fd < 0) {
        if (fd == IPC_RESULT_NOEXISTS_INTERNAL) {
            result = NCD_RESULT_NO_DEVICE;
        } else {
            result = NCD_RESULT_IPC_ERROR;
        }
    } else {
        ncdCommonVector[0].base = ncdCommonResult;
        ncdCommonVector[0].length = sizeof(ncdCommonResult);
        ncdCommonVector[1].base = ncdCommonBuffer;
        ncdCommonVector[1].length = 6;
        if (IOS_Ioctlv(fd, NCD_IOCTL_GET_MAC_ADDRESS, 0, 2, ncdCommonVector) < 0) {
            result = NCD_RESULT_IPC_ERROR;
        } else {
            result = ncdCommonResult[0];
            if (result == NCD_RESULT_SUCCESS) {
                memcpy(address, ncdCommonBuffer, 6);
            }
        }
        if (IOS_Close(fd) < 0) {
            result = NCD_RESULT_FAILURE;
        }
    }
    OSUnlockMutex(&ncdMutex);
    return result;
}

s32 NCDiGetEnabledConfigList(u32* wired, u32* wireless, u32* wirelessType1) {
    s32 result = NCD_RESULT_SUCCESS;
    u32 wiredBits = 0;
    u32 wirelessBits = 0;
    u32 type1Bits = 0;
    NCDConfig* current;
    u8 flags;
    int i;

    LockRight();
    result = ExecConfigCommand("NCDiGetEnabledConfigList", NULL, NCD_IOCTL_READ_CONFIG);
    if (result == NCD_RESULT_SUCCESS) {
        current = ncdCommonBuffer;
        for (i = 0; i < NCD_MAX_PROFILE; i++) {
            NCDProfile* profile = &current->profiles[i];

            flags = profile->flags;
            if (flags & NCD_PROFILE_ENABLED) {
                if (flags & NCD_PROFILE_WIRED) {
                    wiredBits |= 1 << i;
                } else {
                    if (profile->netif.wireless.configMethod != 1) {
                        wirelessBits |= 1 << i;
                    }
                    if (profile->netif.wireless.configMethod == 1) {
                        type1Bits |= 1 << i;
                    }
                }
            }
        }
    }
    OSUnlockMutex(&ncdMutex);
    if (wired != NULL) {
        *wired = wiredBits;
    }
    if (wireless != NULL) {
        *wireless = wirelessBits;
    }
    if (wirelessType1 != NULL) {
        *wirelessType1 = type1Bits;
    }
    return result;
}

// Reads the settings into the buffer of the library or writes them. The name of the caller is not used.
static s32 ExecConfigCommand(const char* name, NCDConfig* config, s32 request) {
    s32 result = NCD_RESULT_SUCCESS;
    s32 fd;

    if (OSGetCurrentThread() == NULL) {
        return NCD_RESULT_NO_THREAD;
    }
    LockRight();
    fd = IOS_Open("/dev/net/ncd/manage", IPC_OPEN_NONE);
    if (fd < 0) {
        if (fd == IPC_RESULT_NOEXISTS_INTERNAL) {
            result = NCD_RESULT_NO_DEVICE;
        } else {
            result = NCD_RESULT_IPC_ERROR;
        }
    } else {
        ncdCommonVector[0].base = ncdCommonBuffer;
        ncdCommonVector[0].length = sizeof(NCDConfig);
        ncdCommonVector[1].base = ncdCommonResult;
        ncdCommonVector[1].length = sizeof(ncdCommonResult);
        switch (request) {
        case NCD_IOCTL_READ_CONFIG:
        case NCD_IOCTL_READ_CONFIG2:
            if (IOS_Ioctlv(fd, request, 0, 2, ncdCommonVector) < 0) {
                result = NCD_RESULT_IPC_ERROR;
            } else {
                result = ncdCommonResult[0];
                if (result == NCD_RESULT_SUCCESS && config != (NCDConfig*)NULL) {
                    memcpy(config, ncdCommonBuffer, sizeof(NCDConfig));
                }
            }
            break;
        case NCD_IOCTL_WRITE_CONFIG:
        case NCD_IOCTL_WRITE_CONFIG2:
            if (config != (NCDConfig*)NULL) {
                memcpy(ncdCommonBuffer, config, sizeof(NCDConfig));
            }
            if (IOS_Ioctlv(fd, request, 1, 1, ncdCommonVector) < 0) {
                result = NCD_RESULT_IPC_ERROR;
            } else {
                result = ncdCommonResult[0];
            }
            break;
        }
        if (IOS_Close(fd) < 0) {
            result = NCD_RESULT_FAILURE;
        }
    }
    OSUnlockMutex(&ncdMutex);
    return result;
}

// Starts the library if needed and locks it; the caller unlocks ncdMutex.
static void LockRight(void) {
    BOOL enabled = OSDisableInterrupts();
    if ((ncdInitialized & 1) == 0) {
        u8* lo;
        u8* hi;

        OSRegisterVersion(s_ncdVersion);
        OSInitMutex(&ncdMutex);
        lo = ROUND_UP_PTR(IPCGetBufferLo(), 32);
        hi = (u8*)IPCGetBufferHi();
        if ((u32)(hi - lo) < NCD_IPC_HEAP_SIZE) {
            OSPanic("ncdsystem.c", 1500, "Could not reserve heap for NCD library from IPC arena");
        }
        IPCSetBufferLo(lo + NCD_IPC_HEAP_SIZE);
        ncdCommonBuffer = (NCDConfig*)lo;
        memset(lo, 0, NCD_IPC_HEAP_SIZE);
        memset(ncdCommonResult, 0, sizeof(ncdCommonResult));
        memset(ncdCommonVector, 0, sizeof(ncdCommonVector));
        ncdInitialized |= 1;
    }
    OSRestoreInterrupts(enabled);
    OSLockMutex(&ncdMutex);
}
