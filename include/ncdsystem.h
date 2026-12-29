#ifndef NCDSYSTEM_H
#define NCDSYSTEM_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Network configuration of the console ("NCD" library). NCDGetCurrentIfConfig, NCDGetCurrentIpConfig and
// NCDiGetEnabledConfigList are named by their strings in the game. Other names of functions, types and members follow
// the
// public decompilation yannicksuter/mscharged-decomp (CC0); the names of the constants are descriptive.

#define NCD_MAX_PROFILE 3

enum {
    NCD_RESULT_SUCCESS = 0,
    NCD_RESULT_FAILURE = -1,
    NCD_RESULT_IPC_ERROR = -2,
    NCD_RESULT_INVALID_ARGUMENT = -3,
    NCD_RESULT_NO_THREAD = -5,
    NCD_RESULT_NO_PROFILE = -7,
    NCD_RESULT_NO_DEVICE = -8
};

enum {
    NCD_MEDIA_WIRELESS = 1,
    NCD_MEDIA_WIRED = 2
};

typedef struct NCDWiredProfile {
    u8 reserved[4];
} NCDWiredProfile;

typedef struct NCDWirelessProfile {
    u8 mUnk000[2];  // never used
    u8 configMethod;  // +0x002
    u8 mUnk003[0x159];  // never used
} NCDWirelessProfile;

typedef union NCDNetifConfig {
    NCDWiredProfile wired;
    NCDWirelessProfile wireless;
} NCDNetifConfig;

// 0x15E bytes
typedef struct NCDIfConfig {
    u8 selectedMedia;      // +0x000, NCD_MEDIA_
    u8 linkTimeout;
    NCDNetifConfig netif;  // +0x002
} NCDIfConfig;

typedef struct NCDIpProfile {
    u8 mUnk00[0x14];  // never used
} NCDIpProfile;

typedef struct NCDIpAdjustProfile {
    u8 mUnk00[0xC];  // never used
} NCDIpAdjustProfile;

// One proxy, 0x148 bytes
typedef struct NCDProxyServerProfile {
    u8 mode;              // +0x000
    u8 authType;          // +0x001
    u8 reserved[2];       // +0x002
    char server[0x100];   // +0x004
    u16 port;             // +0x104
    char username[0x21];  // +0x106
    char password[0x21];  // +0x127
} NCDProxyServerProfile;

typedef struct NCDProxyProfile {
    NCDProxyServerProfile http;  // +0x000
    NCDProxyServerProfile ssl;   // +0x148
    u8 mUnk290[0x50C];           // +0x290, never used
} NCDProxyProfile;

// 0x7C4 bytes
typedef struct NCDIpConfig {
    BOOL useDhcp;               // +0x000
    BOOL useProxy;              // +0x004
    NCDIpProfile ip;            // +0x008
    NCDIpAdjustProfile adjust;  // +0x01C
    NCDProxyProfile proxy;      // +0x028
} NCDIpConfig;

s32 NCDGetCurrentIfConfig(NCDIfConfig* config);  // 0x80697D34
s32 NCDGetCurrentIpConfig(NCDIpConfig* config);  // 0x80697E2C
s32 NCDGetLinkStatus(void);                           // state of the connection, or an error
s32 NCDiGetWirelessMacAddress(u8* address);                    // copies the 6 bytes of the MAC address
s32 NCDiGetEnabledConfigList(u32* wired, u32* wireless, u32* wirelessType1);  // 0x806981B0, one bit for each profile

#ifdef __cplusplus
}
#endif

#endif
