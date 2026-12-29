#include "revolution/WUD/WUDInternal.h"

#include <revolution/BTE.h>
#include <revolution/NAND.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/WPAD.h>
#include <revolution/WUD.h>

#include <string.h>

#define DEBUGPrint(...)

#define BT_VSC_NINTENDO_INSTALL_PATCH 0xFC4F
#define BT_VSC_NINTENDO_WRITE_PATCH 0xFC4C
#define BT_VSC_NINTENDO_SUPER_PEEK_POKE 0xFC0A

// The data of the balance board are at the end of the save file of Wii Fit.
#define WUD_WIIFIT_WBC_INFO_OFFSET 0x4AF18
#define WUD_WIIFIT_SAVE_FILE "/title/00010004/52464e4a/data/RPHealth.dat"


void WUDSecurityCallback(tBTA_DM_SEC_EVT event, tBTA_DM_SEC* pData);
void WUDSearchCallback(tBTA_DM_SEARCH_EVT event, tBTA_DM_SEARCH* pData);
void WUDVendorSpecificCallback(UINT8 len, UINT8* pData);
void WUDDeviceStatusCallback(tBTM_DEV_STATUS status);
void WUDStoredLinkKeyCallback(void* p1);

static void WUDiRemovePatch(void);
static void WUDiWritePatch(void);
static void WUDiInstallPatch(void);



void __wudSyncHandler(void);
void __wudDeleteHandler(void);
void __wudStackHandler(void);
void __wudInitHandler(void);
void __wudShutdownHandler(void);
void __wudInitSub(void);
void __wudModuleRebootCallback(void* p1);
void WUDiMoveTopOfUnusedStdDevice(WUDDevInfo* pInfo);
void __wudLinkKeyEventStackCallback(void* p1);
void __wudSecurityEventStackCallback(tBTA_DM_SEC_EVT event,
                                     tBTA_DM_SEC* pData);
void __wudVendorSpecificEventStackCallback(UINT8 len, UINT8* pData);
void __wudSearchEventStackCallback(tBTA_DM_SEARCH_EVT event,
                                   tBTA_DM_SEARCH* pData);
void __wudDeviceStatusEventStackCallback(tBTM_DEV_STATUS status);
void __wudPowerMangeEventStackCallback(BD_ADDR addr, tBTM_PM_STATUS status,
                                       UINT16 value, UINT8 hciStatus);
void __wudSyncHandler0(OSAlarm* pAlarm, OSContext* pContext);
void __wudInitHandler0(OSAlarm* pAlarm, OSContext* pContext);
void __wudShutdownHandler0(OSAlarm* pAlarm, OSContext* pContext);
void __wudClearControlBlock(void);
void __wudAppendRuntimePatch(void);
BOOL __wudStartSyncDevice(u8 syncType, s8 syncLoopNum, u8 target,
                          BOOL syncSkipChecks);

extern int _wudNandPhase;
extern unsigned char _wudNandLocked;

extern int _wudReadNand;
extern int _wudAbortSync;
extern unsigned char _wudPatchRemoveCmd;
extern unsigned char _wudTarget;

extern unsigned char _wudInstallNum;
extern u8 _wudPatchNum;
extern unsigned int _wudPatchAddress;
extern unsigned int _wudPatchOffset;
extern unsigned int _wudPatchSize;

extern u8 _wudDiscNumResps;
extern s8 _wudDiscRssi;

void SCGetBtCmpDevInfoArray(SCBtCmpDevInfoArray* info);
BOOL SCSetBtCmpDevInfoArray(const SCBtCmpDevInfoArray* info);

WUDCB __rvl_wudcb;
WUDDiscResp _wudDiscResp;
WUDDevInfo _wudDiscWork;
SCBtDeviceInfoArray _scArray;

// Retail .bss layout for this TU's data block (offsets relative to
// __rvl_wudcb at 0x805DDC00): _wudNandWbcInfo 0xD20, _dev_handle_to_bda
// 0xDC0, _wudNandFileInfo 0xE00, _wudNandBlock 0xE8C, handler stack 0xF60,
// _spArray 0x1F60, _dev_handle_queue_size 0x2168, _dev_handle_notack_num
// 0x2188. Defining them here in this order lets MWCC fold them into the
// __rvl_wudcb base register + offset exactly like retail.
WUDWBCInfo _wudNandWbcInfo ALIGN(32);
BD_ADDR_PTR _dev_handle_to_bda[WUD_MAX_DEV_ENTRY];
NANDFileInfo _wudNandFileInfo;
NANDCommandBlock _wudNandBlock;
u8 _wudHandlerStack[0x1000] ALIGN(32);
SCBtCmpDevInfoArray _spArray;
u16 _dev_handle_queue_size[WUD_MAX_DEV_ENTRY];
u16 _dev_handle_notack_num[WUD_MAX_DEV_ENTRY];

// File-scope zero-initialized objects are emitted in reverse declaration order.
u8 _wudDiscNumResps;
s8 _wudDiscRssi;
u8 _wudTarget;
u8 _scFlush;
unsigned int _wudPatchSize;
unsigned int _wudPatchOffset;
unsigned int _wudPatchAddress;
u8 _wudPatchNum;
u8 _wudInstallNum;
u8 _wudNandLocked;
int _wudNandPhase;
u32 _wudNandWbcCrc;
int _linkedWBC;
void (*_initWBC)(void);
u8* _wudNandBufPtr;
u8 __bte_trace_level;
u8 _wudPatchRemoveCmd;
int _wudAbortSync;
int _wudReadNand;
int _wudInitialized;

// clang-format off
u8 _wudWiiRemoteDescriptor[] = {
    0x05, 0x01, // Usage Page (Generic Desktop Ctrls)
    0x09, 0x05, // Usage (Game Pad)

    0xA1, 0x01, // Collection (Application)

    0x85, 0x10,       // Report ID (16)
    0x15, 0x00,       // Logical Minimum (0)
    0x26, 0xFF, 0x00, // Logical Maximum (255)
    0x75, 0x08,       // Report Size (8)
    0x95, 0x01,       // Report Count (1)
    0x06, 0x00, 0xFF, // Usage Page (Vendor Defined 0xFF00)
    0x09, 0x01,       // Usage (0x01)
    0x91, 0x00,       // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x11, // Report ID (17)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x12, // Report ID (18)
    0x95, 0x02, // Report Count (2)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x13, // Report ID (19)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x14, // Report ID (20)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x15, // Report ID (21)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x16, // Report ID (22)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x17, // Report ID (23)
    0x95, 0x06, // Report Count (6)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x18, // Report ID (24)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x19, // Report ID (25)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x1A, // Report ID (26)
    0x95, 0x01, // Report Count (1)
    0x09, 0x01, // Usage (0x01)
    0x91, 0x00, // Output (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)

    0x85, 0x20, // Report ID (32)
    0x95, 0x06, // Report Count (6)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x21, // Report ID (33)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x22, // Report ID (34)
    0x95, 0x04, // Report Count (4)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x30, // Report ID (48)
    0x95, 0x02, // Report Count (2)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x31, // Report ID (49)
    0x95, 0x05, // Report Count (5)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x32, // Report ID (50)
    0x95, 0x0A, // Report Count (10)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x33, // Report ID (51)
    0x95, 0x11, // Report Count (17)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x34, // Report ID (52)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x35, // Report ID (53)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x36, // Report ID (54)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x37, // Report ID (55)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x3D, // Report ID (61)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x3E, // Report ID (62)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0x85, 0x3F, // Report ID (63)
    0x95, 0x15, // Report Count (21)
    0x09, 0x01, // Usage (0x01)
    0x81, 0x00, // Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)

    0xC0,       // End Collection
};
// clang-format on
u8 _wudSuperPeekPokeCmd[12] = {
    0x05, 0x00, 0x9A, 0x0E, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};
// clang-format off
static u8 patch_binary[] = {
    0x70, 0x99, 0x08, 0x00, // address (little-endian)
    0xB4, 0x00, 0x00, 0x00, // size (little-endian)

    // patch data
    0x88, 0x43, 0xD1, 0x07,
    0x09, 0x0C, 0x08, 0x43,
    0xA0, 0x62, 0x19, 0x23,
    0xDB, 0x01, 0x33, 0x80,
    0x7C, 0xF7, 0x88, 0xF8,
    0x28, 0x76, 0x80, 0xF7,
    0x17, 0xFF, 0x43, 0x78,
    0xEB, 0x70, 0x19, 0x23,
    0xDB, 0x01, 0x33, 0x87,
    0x7C, 0xF7, 0xBC, 0xFB,
    0x0B, 0x60, 0xA3, 0x7B,
    0x01, 0x49, 0x0B, 0x60,
    0x90, 0xF7, 0x96, 0xFB,
    0xD8, 0x1D, 0x08, 0x00,
    0x00, 0xF0, 0x04, 0xF8,
    0x00, 0x23, 0x79, 0xF7,
    0xE3, 0xFA, 0x00, 0x00,
    0x00, 0xB5, 0x00, 0x23,
    0x11, 0x49, 0x0B, 0x60,
    0x1D, 0x21, 0xC9, 0x03,
    0x0B, 0x60, 0x7D, 0x20,
    0x80, 0x01, 0x01, 0x38,
    0xFD, 0xD1, 0x0E, 0x4B,
    0x0E, 0x4A, 0x13, 0x60,
    0x47, 0x20, 0x00, 0x21,
    0x96, 0xF7, 0x96, 0xFF,
    0x46, 0x20, 0x00, 0x21,
    0x96, 0xF7, 0x92, 0xFF,
    0x0A, 0x4A, 0x13, 0x68,
    0x0A, 0x48, 0x03, 0x40,
    0x13, 0x60, 0x0A, 0x4A,
    0x13, 0x68, 0x0A, 0x48,
    0x03, 0x40, 0x13, 0x60,
    0x09, 0x4A, 0x13, 0x68,
    0x09, 0x48, 0x03, 0x40,
    0x13, 0x60, 0x00, 0xBD,
    0x24, 0x80, 0x0E, 0x00,
    0x81, 0x03, 0x0F, 0xFE,
    0x5C, 0x00, 0x0F, 0x00,
    0x60, 0xFC, 0x0E, 0x00,
    0xFE, 0xFF, 0x00, 0x00,
    0xFC, 0xFC, 0x0E, 0x00,
    0xFF, 0x9F, 0x00, 0x00,
    0x30, 0xFC, 0x0E, 0x00,
    0x7F, 0xFF, 0x00, 0x00
};
// clang-format on

// clang-format off
static WUDPatchList patch_install = {
    7,
    {
        {0x20, 0xBC, 0x65, 0x01, 0x00, 0x84, 0x42, 0x09, 0xD2, 0x84, 0x42, 0x09, 0xD1},
        {0x21, 0x84, 0x5A, 0x00, 0x00, 0x83, 0xF0, 0x74, 0xFF, 0x09, 0x0C, 0x08, 0x43},
        {0x22, 0x00, 0x61, 0x00, 0x00, 0x83, 0xF0, 0x40, 0xFC, 0x00, 0x00, 0x00, 0x00},
        {0x23, 0xCC, 0x9F, 0x01, 0x00, 0x6F, 0xF0, 0xE4, 0xFC, 0x03, 0x28, 0x7D, 0xD1},
        {0x24, 0x3C, 0x62, 0x01, 0x00, 0x28, 0x20, 0x00, 0xE0, 0x60, 0x8D, 0x23, 0x68},
        {0x25, 0x04, 0x12, 0x01, 0x00, 0x20, 0x1C, 0x20, 0x1C, 0x24, 0xE0, 0xB0, 0x21},
        {0x26, 0x74, 0x2F, 0x00, 0x00, 0x86, 0xF0, 0x18, 0xFD, 0x21, 0x4F, 0x3B, 0x60}
    }
};
// clang-format on
u8 _wudResetAuthCountCmd[28] = {
    0x30, 0x36, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};
static OSAlarm _arm;


BOOL WUDIsLinkedWBC(void) {
    return _linkedWBC;
}

void* App_MEMalloc(u32 size) {
    return _wcb.allocFunc(size);
}

BOOL App_MEMfree(void* pBlock) {
    return _wcb.freeFunc(pBlock);
}

void __wudSyncFlushCallback(SCStatus status) {
    WUDCB* p = &_wcb;


    if (p->syncState != 0) {
        if (status == 0) {
            p->syncState = WUD_STATE_SYNC_COMPLETE;
        } else {
            p->syncState = WUD_STATE_SYNC_ERROR;
        }
    }
}

u8 __wudSyncPrepareSearch(void) {
    WUDCB* p = &_wcb;
    int i;
    WUDDevInfo* pInfo;

    WUDSetVisibility(FALSE, FALSE);

    if (p->syncLoopNum == 0) {
        return WUD_STATE_SYNC_DONE;
    }

    if (WUDiGetLinkNum() == WUD_MAX_CHANNELS &&
        WUDiGetConnNumber() == WUD_MAX_CHANNELS) {

        return WUD_STATE_SYNC_DONE;
    }

    if (p->syncSkipChecks) {
        for (i = 0; i < WUD_MAX_DEV_ENTRY; i++) {
            pInfo = WUDiGetDevInfoIndex(i);

            if (pInfo->status == 9) {
                WUDSetSniffMode(pInfo->devAddr, 0);
                return WUD_STATE_SYNC_PREPARE_SEARCH;
            }
        }
    }

    if (p->syncLoopNum > 0) {
        p->syncLoopNum--;
    }

    p->waitStartSearchFrames = 50;
    return WUD_STATE_SYNC_WAIT_FOR_START_SEARCH;
}

static WUDDevInfo* WUDiGetWBCDevInfo(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo = NULL;
    WUDDevInfoList* pIt;
    BOOL enabled = OSDisableInterrupts();

    for (pIt = p->stdListHead; pIt != NULL; pIt = pIt->next) {
        if (WUD_DEV_NAME_IS_WBC(pIt->devInfo->conf.devName)) {
            pInfo = pIt->devInfo;
        }
    }

    OSRestoreInterrupts(enabled);
    return pInfo;
}

u8 __wudSyncTryConnect(void) {
    WUDSyncState nextState = WUD_STATE_SYNC_ERROR;
    WUDDevInfo* pInfo;

    if (WUD_DEV_NAME_IS_CNT(_wudDiscResp.devName)) {
        _wudDiscWork.status = 2;
        BTA_HhOpen(_wudDiscWork.devAddr, BTA_HH_PROTO_RPT_MODE,
                   BTA_SEC_AUTHENTICATE);
        nextState = WUD_STATE_SYNC_6;
    }

    if (_linkedWBC != 0 && WUD_DEV_NAME_IS_WBC(_wudDiscResp.devName)) {
        pInfo = WUDiGetWBCDevInfo();

        if (pInfo != NULL) {
            if (pInfo->status > 1) {
                return nextState;
            }

            if (WUD_BDCMP(_wudDiscResp.devAddr, pInfo->devAddr) != 0) {
                WUDiMoveBottomStdDevInfoPtr(pInfo);
                WUDiRemoveDevice(pInfo->devAddr);
            }
        }

        _wudDiscWork.status = 2;
        BTA_HhOpen(_wudDiscWork.devAddr, BTA_HH_PROTO_RPT_MODE,
                   BTA_SEC_AUTHENTICATE);
        nextState = WUD_STATE_SYNC_6;
    }

    return nextState;
}

// Checksum of the save data: the sum of the halfwords and the sum of their complements.
static u32 WUDiCalcCheckSum(u32 checkSum, const void* pData, u32 len) {
    const u16* pSrc = pData;
    u32 sum = checkSum >> 16;
    u16 invSum = checkSum;
    int i;

    for (i = 0; i < len / sizeof(u16); i++) {
        sum += *pSrc;
        invSum = (u16)(invSum + ~*pSrc);
        pSrc++;
    }

    return sum << 16 | invSum;
}

static void WUDiSetWBCCheckSum(void) {
    u32 checkSum = WUDiCalcCheckSum(_wudNandWbcCrc, &_wudNandWbcInfo, 0x80);

    memcpy(&_wudNandWbcInfo.checkSum, &checkSum, sizeof(checkSum));
}

static void WUDiSetWBCInfo(BD_ADDR addr, LINK_KEY linkKey, SCDevInfo* pInfo) {
    if (addr != NULL) {
        WUD_BDCPY(_wudNandWbcInfo.addr, addr);
    }

    if (linkKey) {
        memcpy(_wudNandWbcInfo.linkKey, linkKey, LINK_KEY_LEN);
    }

    if (pInfo != NULL) {
        memcpy(&_wudNandWbcInfo.info, pInfo, sizeof(SCDevInfo));
    }
}

u8 __wudSyncVirginStandard(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;

    if (_linkedWBC != 0 && WUD_DEV_NAME_IS_CNT(_wudDiscWork.conf.devName) &&
        WUDiGetWBCDevInfo() != NULL &&
        WUDiGetDevNumber() == WUD_MAX_DEV_ENTRY_FOR_STD) {

        pInfo = p->stdListTail->prev->devInfo;
        WUDiMoveBottomStdDevInfoPtr(pInfo);
        WUDiRemoveDevice(pInfo->devAddr);
    }

    if (WUDiGetDevNumber() == WUD_MAX_DEV_ENTRY_FOR_STD) {
        pInfo = WUDiGetRemoveStdDevice();
        WUDiRemoveDevice(pInfo->devAddr);
    }

    pInfo = WUDiGetNewDevInfo();

    if (pInfo == NULL) {
        return WUD_STATE_SYNC_ERROR;
    }

    if (pInfo->status != 0) {
        return WUD_STATE_SYNC_ERROR;
    }

    memcpy(pInfo, &_wudDiscWork, sizeof(WUDDevInfo));

    WUDiRegisterDevice(pInfo->devAddr);
    WUDiMoveTopStdDevInfoPtr(pInfo);

    if (_linkedWBC != 0 && WUD_DEV_NAME_IS_WBC(pInfo->conf.devName)) {
        WUDiMoveTopOfUnusedStdDevice(pInfo);

        memset(&_scArray.active[4], 0, sizeof(SCBtDeviceInfo));
        WUD_BDCPY(_scArray.active[4].addr, pInfo->devAddr);
        memcpy(&_scArray.active[4].info, &pInfo->conf, sizeof(SCDevInfo));
        memcpy(&_scArray.active[4].info.at_0x14, pInfo->linkKey, LINK_KEY_LEN);

        WUDiSetWBCInfo(pInfo->devAddr, pInfo->linkKey, &pInfo->conf);

        WUDiSetWBCCheckSum();
    }

    _dev_handle_to_bda[pInfo->devHandle] = pInfo->devAddr;

    return WUD_STATE_SYNC_STORED_LINK_KEY_TO_EEPROM;
}

static BOOL WUDiIsScBusy(void) {
    return SCCheckStatus() == SC_STATUS_BUSY;
}

u8 __wudSyncStoredDevInfoToNand(void) {
    WUDSyncState nextState;
    u8 i;
    WUDDevInfoList* pIt;

    if (WUDiIsScBusy()) {
        return WUD_STATE_SYNC_STORED_DEV_INFO_TO_NAND;
    }

    memset(&_scArray.regist, 0,
           sizeof(SCBtDeviceInfo) * WUD_MAX_DEV_ENTRY_FOR_STD);

    _scArray.numRegist = WUDiGetDevNumber();

    for (pIt = _wcb.stdListHead, i = 0; pIt != NULL; i++, pIt = pIt->next) {
        WUD_BDCPY(_scArray.regist[i].addr, pIt->devInfo->devAddr);

        memcpy(&_scArray.regist[i].info, &pIt->devInfo->conf,
               sizeof(SCDevInfo));
    }

    DEBUGPrint("%d devices is stored into SC.\n", i);

    if (!SCSetBtDeviceInfoArray(&_scArray)) {
        return WUD_STATE_SYNC_STORED_DEV_INFO_TO_NAND;
    }

    nextState = WUD_STATE_SYNC_SC_FLUSH;

    if (_linkedWBC != 0 && WUD_DEV_NAME_IS_WBC(_wudDiscWork.conf.devName) &&
        SCGetProductGameRegion() == 0) {
        nextState = WUD_STATE_SYNC_NAND_OPEN;
    }

    return nextState;
}

void __wudOpenWiiFitCallback(s32 result) {

    if (_wcb.syncState != 0) {
        _wcb.syncState = (result == 0) ? 0x65 : 0x19;
    }

    if (_wcb.deleteState != 0) {
        _wcb.deleteState = (result == 0) ? 0x65 : 0x5;
    }

    _wudNandLocked = 0;
}

void __wudSeekWiiFitCallback(s32 result) {

    if (_wcb.syncState != 0) {
        _wcb.syncState = ((u32)(result - 0x40000) == 0xAF18) ? 0x66 : 0x19;
    }

    if (_wcb.deleteState != 0) {
        _wcb.deleteState = ((u32)(result - 0x40000) == 0xAF18) ? 0x66 : 0x5;
    }

    _wudNandLocked = 0;
}

void __wudUpdateWiiFitCallback(s32 result) {

    if (_wcb.syncState != 0) {
        _wcb.syncState = (result == 0x84) ? 0x67 : 0x19;
    }

    if (_wcb.deleteState != 0) {
        _wcb.deleteState = (result == 0x84) ? 0x67 : 0x5;
    }

    _wudNandLocked = 0;
}

void __wudCloseWiiFitCallback(s32 result) {

    if (_wcb.syncState != 0) {
        _wcb.syncState = 0x19;
    }

    if (_wcb.deleteState != 0) {
        _wcb.deleteState = 0x5;
    }

    _wudNandLocked = 0;
}

u8 __wudSyncDone(void) {
    WUDCB* p = &_wcb;
    WUDSyncDeviceCallback cb;
    int i;
    WUDDevInfo* pDev;

    if (p->syncSkipChecks != 0) {
        for (i = 0; i < WUD_MAX_DEV_ENTRY; i++) {
            tBTM_PM_PWR_MD block;

            pDev = WUDiGetDevInfoIndex(i);

            if (pDev->status == 8) {
                block.mode = BTM_PM_MD_SNIFF;
                block.max = 8;
                block.min = 8;
                block.attempt = 1;
                block.timeout = 0;

                BTM_SetPowerMode(_wcb.pmID, pDev->devAddr, &block);
                return WUD_STATE_SYNC_DONE;
            }
        }
    }

    OSCancelAlarm(&p->alarm);

    if (_wudAbortSync == 0) {
        WUDSetVisibility(FALSE, TRUE);
    }

    cb = p->syncType == WUD_SYNC_TYPE_STANDARD ? p->syncStdCB : p->syncSmpCB;

    if (cb != NULL) {
        cb(1, p->syncedNum);
    }

    return WUD_STATE_SYNC_START;
}

static BOOL WUDiIsLinkKeyBusy(void) {
    return _wcb.linkKeyState != WUD_STATE_LINK_KEY_START ? TRUE : FALSE;
}

static u8 WUDiWaitForStartSearch(void) {
    WUDCB* p = &_wcb;

    if (p->syncLoopNum == 0) {
        return WUD_STATE_SYNC_DONE;
    }

    if (WUDiGetLinkNum() == WUD_MAX_CHANNELS &&
        WUDiGetConnNumber() == WUD_MAX_CHANNELS) {
        return WUD_STATE_SYNC_DONE;
    }

    if (--p->waitStartSearchFrames < 0) {
        return WUD_STATE_SYNC_START_SEARCH;
    }

    return WUD_STATE_SYNC_WAIT_FOR_START_SEARCH;
}

static void WUDiClearDiscoverResult(void) {
    _wudDiscNumResps = 0;
    memset(&_wudDiscResp, 0, sizeof(WUDDiscResp));
}

static u8 WUDiStartSearch(void) {
    WUDCB* p = &_wcb;
    tBTA_DM_INQ dm_inq;

    dm_inq.mode = BTM_LIMITED_INQUIRY;
    dm_inq.max_resps = 1;
    dm_inq.report_dup = FALSE;

    if (p->syncSkipChecks) {
        dm_inq.duration = 5 - 2;
    } else if (p->syncType == WUD_SYNC_TYPE_STANDARD) {
        dm_inq.duration =
            (WUDiGetLinkNum() == WUD_MAX_CHANNELS - 1 ? 10 : 5) - p->syncLoopNum;
    } else {
        dm_inq.duration =
            WUDiGetLinkNum() == WUD_MAX_CHANNELS - 1 ? 10 - 2 : 5 - 2;
    }

    WUDiClearDiscoverResult();
    BTA_DmSearch(&dm_inq, 0, __wudSearchEventStackCallback);

    return WUD_STATE_SYNC_WAIT_FOR_SEARCH_RESULT;
}

static u8 WUDiWaitForSearchResult(void) {
    if (WUDiGetLinkNum() == WUD_MAX_CHANNELS &&
        WUDiGetConnNumber() == WUD_MAX_CHANNELS) {

        BTA_DmSearchCancel();
        return WUD_STATE_SYNC_CANCEL_SEARCH;
    }

    return WUD_STATE_SYNC_WAIT_FOR_SEARCH_RESULT;
}

static u8 WUDiNextStepBySearchResult(void) {
    u8 nextState = WUD_STATE_SYNC_PREPARE_SEARCH;

    if (_wudDiscNumResps > 0) {
        if (WUD_DEV_NAME_IS_CNT(_wudDiscResp.devName)) {
            nextState = WUD_STATE_SYNC_IS_EXISTED_DEVICE;
        }

        if (_linkedWBC != 0 && WUD_DEV_NAME_IS_WBC(_wudDiscResp.devName)) {
            nextState = WUD_STATE_SYNC_IS_EXISTED_DEVICE;
        }

        if (_wudDiscRssi < _wcb.syncRssi) {
            nextState = WUD_STATE_SYNC_PREPARE_SEARCH;
        }
    }

    if (_wcb.syncType == WUD_SYNC_TYPE_STANDARD &&
        nextState == WUD_STATE_SYNC_PREPARE_SEARCH) {

        nextState = WUD_STATE_SYNC_WAIT_FOR_INCOMING;
        _wcb.waitIncomingFrames = WUDiGetLinkNum() == WUD_MAX_CHANNELS - 1 ? 200 : 100;
        WUDSetVisibility(FALSE, TRUE);
    }

    return nextState;
}

static u8 WUDiWaitForIncomingConnection(void) {
    u8 nextState = WUD_STATE_SYNC_WAIT_FOR_INCOMING;

    if (WUDiGetLinkNum() == WUD_MAX_CHANNELS &&
        WUDiGetConnNumber() == WUD_MAX_CHANNELS) {
        nextState = WUD_STATE_SYNC_DONE;
    }

    _wcb.waitIncomingFrames--;

    if (_wcb.waitIncomingFrames < 0) {
        nextState = WUD_STATE_SYNC_PREPARE_SEARCH;
    }

    return nextState;
}

static u8 WUDiCheckDeviceDataBase(void) {
    WUDDevInfo* pInfo;
    u8 nextState = WUD_STATE_SYNC_PREPARE_FOR_UNKNOWN_DEVICE;

    pInfo = WUDiGetDevInfo(_wudDiscResp.devAddr);

    if (pInfo != NULL) {
        memcpy(&_wudDiscWork, pInfo, sizeof(WUDDevInfo));
        nextState = WUD_STATE_SYNC_PREPARE_FOR_EXISTED_DEVICE;
    }

    return nextState;
}

static u8 WUDiExistedDevice(void) {
    WUDDevInfo* pWork = &_wudDiscWork;

    pWork->status = 1;

    switch (pWork->syncType) {
    case 0:
    case 2:
    case 4:
    case 5: {
        if (_wcb.syncType == WUD_SYNC_TYPE_STANDARD) {
            WUDiMoveBottomStdDevInfoPtr(pWork);
            WUDiRemoveDevice(pWork->devAddr);
            return WUD_STATE_SYNC_PREPARE_FOR_UNKNOWN_DEVICE;
        } else {
            pWork->syncType = 4;
        }

        break;
    }

    case 1:
    case 3: {
        WUDiMoveBottomSmpDevInfoPtr(pWork);
        WUDiRemoveDevice(_wcb.smpListTail->devInfo->devAddr);
        return WUD_STATE_SYNC_PREPARE_FOR_UNKNOWN_DEVICE;
    }
    }

    return WUD_STATE_SYNC_TRY_CONNECT;
}

static u8 WUDiUnknownDevice(void) {
    WUDDevInfo* pWork = &_wudDiscWork;

    pWork->status = 1;
    pWork->syncType = _wcb.syncType == WUD_SYNC_TYPE_STANDARD ? 0 : 1;

    WUD_BDCPY(pWork->devAddr, _wudDiscResp.devAddr);
    memcpy(pWork->conf.devName, _wudDiscResp.devName,
           sizeof(_wudDiscResp.devName));
    memset(pWork->linkKey, 0, LINK_KEY_LEN);

    return WUD_STATE_SYNC_TRY_CONNECT;
}

static u8 WUDiVirginSimpleSync(void) {
    WUDDevInfo* pInfo;

    if (WUDiGetDevSmpNumber() == WUD_MAX_DEV_ENTRY_FOR_SMP) {
        pInfo = WUDiGetRemoveSmpDevice();
        WUDiRemoveDevice(pInfo->devAddr);
    }

    pInfo = WUDiGetNewDevInfo();

    if (pInfo == NULL) {
        return WUD_STATE_SYNC_ERROR;
    }

    if (pInfo->status != 0) {
        return WUD_STATE_SYNC_ERROR;
    }

    memcpy(pInfo, &_wudDiscWork, sizeof(WUDDevInfo));

    WUDiRegisterDevice(pInfo->devAddr);
    WUDiMoveTopSmpDevInfoPtr(pInfo);

    _dev_handle_to_bda[pInfo->devHandle] = pInfo->devAddr;

    return WUD_STATE_SYNC_COMPLETE;
}

static u8 WUDiChangeSimpleToStandard(void) {
    WUDiMoveBottomSmpDevInfoPtr(&_wudDiscWork);
    WUDiRemoveDevice(_wcb.smpListTail->devInfo->devAddr);
    return __wudSyncVirginStandard();
}

static u8 WUDiRegisterSyncDevice(void) {
    u8 nextState;

    switch (_wudDiscWork.syncType) {
    case 1: {
        nextState = WUD_STATE_SYNC_VIRGIN_SIMPLE;
        break;
    }

    case 0: {
        nextState = WUD_STATE_SYNC_VIRGIN_STANDARD;
        break;
    }

    case 5: {
        nextState = WUD_STATE_SYNC_CHANGE_SIMPLE_TO_STANDARD;
        break;
    }

    case 3: {
        nextState = WUD_STATE_SYNC_COMPLETE;
        break;
    }

    case 4: {
        nextState = WUD_STATE_SYNC_STORED_LINK_KEY_TO_EEPROM;
        break;
    }

    case 2: {
        nextState = WUD_STATE_SYNC_STORED_LINK_KEY_TO_EEPROM;
        break;
    }

    default: {
        break;
    }
    }

    return nextState;
}

static u8 WUDiStoredLinkKey(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;

    if (WUDiIsLinkKeyBusy()) {
        return WUD_STATE_SYNC_STORED_LINK_KEY_TO_EEPROM;
    }

    if (_linkedWBC != 0 && WUD_DEV_NAME_IS_WBC(_wudDiscWork.conf.devName)) {
        return WUD_STATE_SYNC_STORED_DEV_INFO_TO_NAND;
    }

    pInfo = WUDiGetDevInfo(_wudDiscWork.devAddr);
    p->linkKeyState = WUD_STATE_LINK_KEY_WRITING;

    BTM_WriteStoredLinkKey(1, &pInfo->devAddr, &pInfo->linkKey,
                           __wudLinkKeyEventStackCallback);

    return WUD_STATE_SYNC_WAIT_FOR_STORING;
}

static u8 WUDiWaitFinishStoring(void) {
    return !WUDiIsLinkKeyBusy() ? WUD_STATE_SYNC_STORED_DEV_INFO_TO_NAND
                                : WUD_STATE_SYNC_WAIT_FOR_STORING;
}

static u8 WUDiWaitFinishReading(void) {
    u8 nextState = WUD_STATE_SYNC_WAIT_FOR_READING;

    if (!WUDiIsLinkKeyBusy()) {
        nextState = WUD_STATE_SYNC_VIRGIN_STANDARD;
        WUDiRemoveDevice(_wcb.pairAddr);
    }

    return nextState;
}

static void WUDiSaveFlush(void) {
    WUDCB* p = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    p->syncState = WUD_STATE_SYNC_13;
    OSRestoreInterrupts(enabled);

    SCFlushAsync(__wudSyncFlushCallback);
}

static u8 WUDiSyncComplete(void) {
    _wcb.syncedNum++;

    memset(&_wudDiscWork, 0, sizeof(WUDDevInfo));

    return _wcb.syncType == WUD_SYNC_TYPE_STANDARD
               ? WUD_STATE_SYNC_DONE
               : WUD_STATE_SYNC_PREPARE_SEARCH;
}

static u8 WUDiSyncError(void) {
    memset(&_wudDiscWork, 0, sizeof(WUDDevInfo));

    return _wcb.syncType == WUD_SYNC_TYPE_STANDARD
               ? WUD_STATE_SYNC_DONE
               : WUD_STATE_SYNC_PREPARE_SEARCH;
}

void __wudSyncHandler(void) {
    WUDCB* p = &_wcb;

    switch (p->syncState) {
    case WUD_STATE_SYNC_PREPARE_SEARCH: {
        p->syncState = __wudSyncPrepareSearch();
        break;
    }

    case WUD_STATE_SYNC_WAIT_FOR_START_SEARCH: {
        p->syncState = WUDiWaitForStartSearch();
        break;
    }

    case WUD_STATE_SYNC_START_SEARCH: {
        p->syncState = WUDiStartSearch();
        break;
    }

    case WUD_STATE_SYNC_CHECK_SEARCH_RESULT: {
        p->syncState = WUDiNextStepBySearchResult();
        break;
    }

    case WUD_STATE_SYNC_IS_EXISTED_DEVICE: {
        p->syncState = WUDiCheckDeviceDataBase();
        break;
    }

    case WUD_STATE_SYNC_PREPARE_FOR_EXISTED_DEVICE: {
        p->syncState = WUDiExistedDevice();
        break;
    }

    case WUD_STATE_SYNC_PREPARE_FOR_UNKNOWN_DEVICE: {
        p->syncState = WUDiUnknownDevice();
        break;
    }

    case WUD_STATE_SYNC_TRY_CONNECT: {
        p->syncState = __wudSyncTryConnect();
        break;
    }

    case WUD_STATE_SYNC_REGISTER_DEVICE: {
        p->syncState = WUDiRegisterSyncDevice();
        break;
    }

    case WUD_STATE_SYNC_VIRGIN_SIMPLE: {
        p->syncState = WUDiVirginSimpleSync();
        break;
    }

    case WUD_STATE_SYNC_VIRGIN_STANDARD: {
        p->syncState = __wudSyncVirginStandard();
        break;
    }

    case WUD_STATE_SYNC_CHANGE_SIMPLE_TO_STANDARD: {
        p->syncState = WUDiChangeSimpleToStandard();
        break;
    }

    case WUD_STATE_SYNC_STORED_LINK_KEY_TO_EEPROM: {
        p->syncState = WUDiStoredLinkKey();
        break;
    }

    case WUD_STATE_SYNC_WAIT_FOR_STORING: {
        p->syncState = WUDiWaitFinishStoring();
        break;
    }

    case WUD_STATE_SYNC_STORED_DEV_INFO_TO_NAND: {
        p->syncState = __wudSyncStoredDevInfoToNand();
        break;
    }

    case WUD_STATE_SYNC_SC_FLUSH: {
        WUDiSaveFlush();
        break;
    }

    case WUD_STATE_SYNC_WAIT_FOR_READING: {
        p->syncState = WUDiWaitFinishReading();
        break;
    }

    case WUD_STATE_SYNC_COMPLETE: {
        p->syncState = WUDiSyncComplete();
        break;
    }

    case WUD_STATE_SYNC_ERROR: {
        p->syncState = WUDiSyncError();
        break;
    }

    case WUD_STATE_SYNC_DONE: {
        p->syncState = __wudSyncDone();
        break;
    }

    case WUD_STATE_SYNC_WAIT_FOR_SEARCH_RESULT: {
        p->syncState = WUDiWaitForSearchResult();
        break;
    }

    case WUD_STATE_SYNC_WAIT_FOR_INCOMING: {
        p->syncState = WUDiWaitForIncomingConnection();
        break;
    }

    case WUD_STATE_SYNC_NAND_OPEN: {
        char* pFile = WUD_WIIFIT_SAVE_FILE;

        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDOpenAsync(pFile, &_wudNandFileInfo, NAND_ACCESS_WRITE,
                      (NANDAsyncCallback)__wudOpenWiiFitCallback,
                      &_wudNandBlock);
        break;
    }

    case WUD_STATE_SYNC_NAND_SEEK: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDSeekAsync(&_wudNandFileInfo, WUD_WIIFIT_WBC_INFO_OFFSET, NAND_SEEK_BEG,
                      (NANDAsyncCallback)__wudSeekWiiFitCallback,
                      &_wudNandBlock);
        break;
    }

    case WUD_STATE_SYNC_NAND_WRITE: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDWriteAsync(&_wudNandFileInfo, &_wudNandWbcInfo, 0x84,
                       (NANDAsyncCallback)__wudUpdateWiiFitCallback,
                       &_wudNandBlock);
        break;
    }

    case WUD_STATE_SYNC_NAND_CLOSE: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;
        NANDCloseAsync(&_wudNandFileInfo,
                       (NANDAsyncCallback)__wudCloseWiiFitCallback,
                       &_wudNandBlock);
        break;
    }

    case WUD_STATE_SYNC_6:
    case WUD_STATE_SYNC_13:
    case WUD_STATE_SYNC_CANCEL_SEARCH: {
        break;
    }
    }
}

void __wudSyncHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wudSyncHandler,
                    _wudHandlerStack + sizeof(_wudHandlerStack));
}

void __wudDeleteFlushCallback(SCStatus status) {
    WUDCB* p = &_wcb;


    if (p->deleteState != 0) {
        p->deleteState = WUD_STATE_DELETE_DONE;
    }
}

u8 __wudDeleteDisconnectAll(void) {
    int i;
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        pInfo = &p->stdDevs[i];

        if (pInfo->status > 1) {
            btm_remove_acl(pInfo->devAddr);
        }
    }

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        pInfo = &p->smpDevs[i];

        if (pInfo->status > 1) {
            btm_remove_acl(pInfo->devAddr);
        }
    }

    return WUD_STATE_DELETE_CLEANUP_DATABASE;
}

u8 __wudDeleteCleanupDatabase(void) {
    int i;
    WUDCB* p = &_wcb;

    if (WUDiGetLinkNum() != 0) {
        return WUD_STATE_DELETE_CLEANUP_DATABASE;
    }

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (p->stdDevs[i].status == 1) {
            WUDiRemoveDevice(p->stdDevs[i].devAddr);
        }
    }

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        if (p->smpDevs[i].status == 1) {
            WUDiRemoveDevice(p->smpDevs[i].devAddr);
        }
    }

    if (_linkedWBC != 0) {
        if (SCGetProductGameRegion() == 0) {
            LINK_KEY linkKey = {0};

            WUDiSetWBCInfo(NULL, linkKey, NULL);

            WUDiSetWBCCheckSum();

            return WUD_STATE_DELETE_NAND_OPEN;
        }

        return WUD_STATE_DELETE_CLEANUP_SETTING;
    }

    return WUD_STATE_DELETE_CLEANUP_SETTING;
}

void __wudDeleteHandler(void) {
    WUDCB* p = &_wcb;
    BOOL success;
    BOOL enabled;
    u8 connectable;

    p->syncState = WUD_STATE_SYNC_START;

    switch (p->deleteState) {
    case WUD_STATE_DELETE_DISALLOW_INCOMING: {
        BTA_DmSetVisibility(FALSE, FALSE);
        p->deleteState = WUD_STATE_DELETE_DISCONNECT_ALL;
        break;
    }

    case WUD_STATE_DELETE_DISCONNECT_ALL: {
        p->deleteState = __wudDeleteDisconnectAll();
        break;
    }

    case WUD_STATE_DELETE_CLEANUP_DATABASE: {
        p->deleteState = __wudDeleteCleanupDatabase();
        break;
    }

    case WUD_STATE_DELETE_CLEANUP_SETTING: {
        if (SCCheckStatus() == SC_STATUS_BUSY) {
            break;
        }

        memset(&_scArray, 0, sizeof(_scArray));
        memset(&_spArray, 0, sizeof(_spArray));

        success = SCSetBtDeviceInfoArray(&_scArray);
        success |= SCSetBtCmpDevInfoArray(&_spArray);

        if (success) {
            p->deleteState = WUD_STATE_DELETE_6;
            SCFlushAsync(__wudDeleteFlushCallback);
        } else {
            p->deleteState = WUD_STATE_DELETE_DONE;
        }
        break;
    }

    case WUD_STATE_DELETE_7: {
        break;
    }

    case WUD_STATE_DELETE_DONE: {
        enabled = OSDisableInterrupts();
        connectable = p->connectable;
        OSRestoreInterrupts(enabled);

        enabled = OSDisableInterrupts();
        p->discoverable = FALSE;
        p->connectable = connectable;
        OSRestoreInterrupts(enabled);

        BTA_DmSetVisibility(FALSE, connectable);

        OSCancelAlarm(&p->alarm);
        p->deleteState = WUD_STATE_DELETE_START;

        if (p->clearDevCB != NULL) {
            p->clearDevCB(WUD_RESULT_DELETE_COMPLETE);
        }

        p->deleteState = WUD_STATE_DELETE_START;
        break;
    }

    case WUD_STATE_DELETE_NAND_OPEN: {
        char* pFile = WUD_WIIFIT_SAVE_FILE;
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDOpenAsync(pFile, &_wudNandFileInfo,
                      NAND_ACCESS_WRITE,
                      (NANDAsyncCallback)__wudOpenWiiFitCallback,
                      &_wudNandBlock);
        break;
    }

    case WUD_STATE_DELETE_NAND_SEEK: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDSeekAsync(&_wudNandFileInfo, WUD_WIIFIT_WBC_INFO_OFFSET, NAND_SEEK_BEG,
                      (NANDAsyncCallback)__wudSeekWiiFitCallback,
                      &_wudNandBlock);
        break;
    }

    case WUD_STATE_DELETE_NAND_WRITE: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;

        NANDWriteAsync(&_wudNandFileInfo, &_wudNandWbcInfo, 0x84,
                       (NANDAsyncCallback)__wudUpdateWiiFitCallback,
                       &_wudNandBlock);
        break;
    }

    case WUD_STATE_DELETE_NAND_CLOSE: {
        if (_wudNandLocked != 0) {
            break;
        }

        _wudNandLocked = 1;
        NANDCloseAsync(&_wudNandFileInfo,
                       (NANDAsyncCallback)__wudCloseWiiFitCallback,
                       &_wudNandBlock);
        break;
    }
    }
}

void __wudDeleteHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wudDeleteHandler,
                    _wudHandlerStack + sizeof(_wudHandlerStack));
}

u8 __wudStackCheckDeviceInfo(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    int i;

    if (p->linkKeyState == WUD_STATE_LINK_KEY_START) {
        for (i = 0; i < WUD_MAX_DEV_ENTRY; i++) {
            pInfo = WUDiGetDevInfoIndex(i);
            if (pInfo->status == 0) {
                continue;
            }

            if (pInfo->UNK_0x5C == 1) {
                p->linkKeyState = WUD_STATE_LINK_KEY_DELETING;
                BTM_DeleteStoredLinkKey(pInfo->devAddr,
                                        __wudLinkKeyEventStackCallback);

                pInfo->UNK_0x5C = 0;
                return WUD_STATE_STACK_CHECK_DEVICE_INFO;
            }

            if (pInfo->UNK_0x5C != 3) {
                WUDiRemoveDevInfo(pInfo->devAddr);
            }
        }

        return WUD_STATE_STACK_DONE;
    }

    return WUD_STATE_STACK_CHECK_DEVICE_INFO;
}

static u8 WUDiCheckRegisteredDeviceInfo(void) {
    WUDCB* p = &_wcb;

    // Set by BTA_HH_ENABLE_EVT
    if (p->hhFlags == 1) {
        p->linkKeyState = WUD_STATE_LINK_KEY_READING;
        BTM_ReadStoredLinkKey(NULL, __wudLinkKeyEventStackCallback);
    }

    return WUD_STATE_STACK_CHECK_DEVICE_INFO;
}

static u8 WUDiStackSetupComplete(void) {
    WUDCB* p = &_wcb;

    if (p->linkKeyState == WUD_STATE_LINK_KEY_START) {
        OSCancelAlarm(&p->alarm);
        WUDiGetFirmwareVersion();
        return WUD_STATE_STACK_INITIALIZED;
    }

    return WUD_STATE_STACK_CHECK_DEVICE_INFO;
}

void __wudStackHandler(void) {
    WUDCB* p = &_wcb;

    switch (p->stackState) {
    case WUD_STATE_STACK_GET_STORED_LINK_KEY: {
        p->stackState = WUDiCheckRegisteredDeviceInfo();
        break;
    }

    case WUD_STATE_STACK_CHECK_DEVICE_INFO: {
        p->stackState = __wudStackCheckDeviceInfo();
        break;
    }

    case WUD_STATE_STACK_DONE: {
        p->stackState = WUDiStackSetupComplete();
        break;
    }
    }
}

void __wudStackHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wudStackHandler,
                    _wudHandlerStack + sizeof(_wudHandlerStack));
}

void __wudInitFlushCallback(SCStatus status) {

    _wcb.initState = WUD_STATE_INIT_DONE;
}

static void WUDiSetHidDevInfo(WUDDevInfo* pInfo) {
    pInfo->subclass = 2; // subclass 2 is marked as reserved

    pInfo->hhAttrMask = BTA_HH_SEC_REQUIRED | BTA_HH_BATTERY_POWER |
                        BTA_HH_REMOTE_WAKE | BTA_HH_SUP_TOUT_AVLBL |
                        BTA_HH_RECONN_INIT;

    pInfo->appID = 3;
}

static BOOL WUDiIsStdDevice(BD_ADDR addr) {
    int i;

    for (i = 0; i < _scArray.numRegist; i++) {
        if (WUD_BDCMP(_scArray.regist[i].addr, addr) == 0) {
            return TRUE;
        }
    }

    return FALSE;
}

// The loop headers and the jump into the else branch follow the published
// source of this library (robojumper/sdk_2009-12-11, WUD.c).
u8 __wudInitDevInfo(void) {
    BD_ADDR zeroAddr;
    int i;
    int j;
    u32 numRegist;
    u8 count;
    WUDDevInfo* pInfo;

    memset(&_scArray, 0, sizeof(_scArray));
    memset(&_spArray, 0, sizeof(_spArray));
    memset(zeroAddr, 0, BD_ADDR_LEN);

    SCGetBtDeviceInfoArray(&_scArray);
    SCGetBtCmpDevInfoArray(&_spArray);

    _wcb.syncType = WUD_SYNC_TYPE_STANDARD;

    for (i = 0, numRegist = _scArray.numRegist, count = 0;
         i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (numRegist == 0) {
            break;
        }

        if (!WUD_DEV_NAME_IS_CNT(_scArray.regist[i].info.devName)) {
            memset(&_scArray.regist[i], 0, sizeof(SCBtDeviceInfo));
        }

        if (WUD_BDCMP(_scArray.regist[i].addr, zeroAddr) == 0) {
            if (i < WUD_MAX_DEV_ENTRY_FOR_STD - 1) {
                for (j = i + 1; j < WUD_MAX_DEV_ENTRY_FOR_STD; j++) {
                    if (WUD_DEV_NAME_IS_CNT(_scArray.regist[j].info.devName)) {
                        memcpy(&_scArray.regist[i], &_scArray.regist[j],
                               sizeof(SCBtDeviceInfo));
                        memset(&_scArray.regist[j], 0, sizeof(SCBtDeviceInfo));
                        goto have_entry;
                    }
                }
            }
        } else {
        have_entry:
            pInfo = WUDiGetNewDevInfo();

            if (pInfo != NULL) {
                WUD_BDCPY(pInfo->devAddr, _scArray.regist[i].addr);
                memcpy(&pInfo->conf, &_scArray.regist[i].info, sizeof(SCDevInfo));

                pInfo->status = 1;
                pInfo->syncType = 0;
                pInfo->UNK_0x5C = 2;
                WUDiSetHidDevInfo(pInfo);

                count++;
                numRegist--;
            }
        }
    }

    if (_linkedWBC != 0 &&
        WUD_DEV_NAME_IS_WBC(_scArray.active[4].info.devName)) {

        pInfo = WUDiGetNewDevInfo();

        if (pInfo == NULL) {
            pInfo = WUDiGetDevInfoIndex(WUD_MAX_DEV_ENTRY_FOR_STD - 1);
            count--;
        }

        WUD_BDCPY(pInfo->devAddr, _scArray.active[4].addr);
        memcpy(&pInfo->conf, &_scArray.active[4].info,
               sizeof("Nintendo RVL-CNT-01") - 1);
        memcpy(pInfo->linkKey, &_scArray.active[4].info.at_0x14, LINK_KEY_LEN);

        pInfo->status = 1;
        pInfo->syncType = 0;
        WUDiSetHidDevInfo(pInfo);
        pInfo->UNK_0x5C = 3;

        memset(&_scArray.regist[count], 0, sizeof(SCBtDeviceInfo));
        WUD_BDCPY(_scArray.regist[count].addr, _scArray.active[4].addr);
        memcpy(&_scArray.regist[count].info, &_scArray.active[4].info,
               sizeof("Nintendo RVL-CNT-01") - 1);

        count++;
    }

    _scArray.numRegist = count;

    _wcb.syncType = WUD_SYNC_TYPE_SIMPLE;

    for (i = WUD_MAX_DEV_ENTRY_FOR_SMP - 1, numRegist = _spArray.numRegist;
         i >= 0; i--) {
        if (numRegist == 0) {
            break;
        }

        if (WUD_BDCMP(_spArray.regist[i].addr, zeroAddr) == 0) {
            continue;
        }

        if (WUDiIsStdDevice(_spArray.regist[i].addr)) {
            continue;
        }

        pInfo = WUDiGetNewDevInfo();

        if (pInfo != NULL) {
            WUD_BDCPY(pInfo->devAddr, _spArray.regist[i].addr);
            memcpy(&pInfo->conf, &_spArray.regist[i].info, sizeof(SCDevInfo));
            memcpy(pInfo->linkKey, &_spArray.regist[i].linkKey, LINK_KEY_LEN);

            pInfo->status = 1;
            pInfo->syncType = 1;
            pInfo->UNK_0x5C = 3;

            if (memcmp(pInfo->conf.devName, "Nintendo RVL-CNT-01",
                       sizeof("Nintendo RVL-CNT-01") - 1) == 0) {
                WUDiSetHidDevInfo(pInfo);
            }

            WUDiMoveTopSmpDevInfoPtr(pInfo);

            numRegist--;
        }
    }

    _wcb.syncType = WUD_SYNC_TYPE_STANDARD;
    _wcb.initState = WUD_STATE_INIT_FLUSH;

    memset(&_spArray, 0, sizeof(_spArray));

    SCSetBtDeviceInfoArray(&_scArray);
    SCSetBtCmpDevInfoArray(&_spArray);
    SCFlushAsync(__wudInitFlushCallback);

    return WUD_STATE_INIT_DONE;
}

void __wudNandResultCallback(s32 result) {
    s32 phase = _wudNandPhase;
    _wudNandLocked = 0;

    switch (phase) {
    case 1: {
        s32 newPhase = 0xFF;
        if (result == 0) {
            newPhase = phase + 1;
        }
        _wudNandPhase = newPhase;
        break;
    }

    case 2: {
        s32 newPhase = 5;
        if (result == 0) {
            newPhase = phase + 1;
        }
        _wudNandPhase = newPhase;
        break;
    }

    case 3: {
        s32 newPhase = 5;
        if ((u32)(result - 0x40000) == 0xB000) {
            newPhase = phase + 1;
        }
        _wudNandPhase = newPhase;
        break;
    }

    default:
        _wudNandPhase = 6;
        break;
    }
}

void __wudNandFlushCallback(SCStatus status) {
    _wudNandLocked = 0;
    _wudNandPhase = _wudNandPhase + 1;
}

u8 __wudGetDevInfoFromWiiFit(void) {
    WUDCB* p = &_wcb;
    const char* pAppName = "RFNJ";
    char* pFile = WUD_WIIFIT_SAVE_FILE;
    u8 nextState = WUD_STATE_INIT_GET_WBC_INFO;
    u8 zero[0x10] = {0};
    u32 checkSum;
    u32 savedCheckSum;

    if (_wudNandLocked != 0) {
        return WUD_STATE_INIT_GET_WBC_INFO;
    }

    if (_wudNandBufPtr == NULL || ((u32)_wudNandBufPtr & 0x1F) != 0) {
        OSPanic("WUD.c", 2745,
                "Error: the workarea for synchronizing WBC pairing information is not allocated.\n");
    }

    switch (_wudNandPhase) {
    case 0: {
        _wudNandPhase = NANDInit() == NAND_RESULT_OK ? 1 : 0xFF;
        break;
    }

    case 1: {
        if (SCGetProductGameRegion() == 0) {
            _wudNandLocked = 1;
            _wudNandWbcCrc = 0;

            NANDOpenAsync(pFile, &_wudNandFileInfo, NAND_ACCESS_READ,
                          (NANDAsyncCallback)__wudNandResultCallback,
                          &_wudNandBlock);
        } else {
            _wudNandPhase = 6;
        }
        break;
    }

    case 2: {
        _wudNandLocked = 1;

        NANDSeekAsync(&_wudNandFileInfo, 0, NAND_SEEK_BEG,
                      (NANDAsyncCallback)__wudNandResultCallback,
                      &_wudNandBlock);
        break;
    }

    case 3: {
        _wudNandLocked = 1;

        NANDReadAsync(&_wudNandFileInfo, _wudNandBufPtr, 0x4B000,
                      (NANDAsyncCallback)__wudNandResultCallback,
                      &_wudNandBlock);
        break;
    }

    case 4: {
        memcpy(&_wudNandWbcInfo, _wudNandBufPtr + WUD_WIIFIT_WBC_INFO_OFFSET, 0x80);
        memcpy(&savedCheckSum, _wudNandBufPtr + WUD_WIIFIT_WBC_INFO_OFFSET + 0x80, sizeof(u32));


        _wudNandWbcCrc =
            WUDiCalcCheckSum(0, _wudNandBufPtr, WUD_WIIFIT_WBC_INFO_OFFSET);
        checkSum =
            WUDiCalcCheckSum(_wudNandWbcCrc,
                             _wudNandBufPtr + WUD_WIIFIT_WBC_INFO_OFFSET, 0x80);

        if (savedCheckSum != checkSum) {
            _wudNandPhase = 5;
            break;
        }

        if (memcmp(_wudNandWbcInfo.addr, zero, sizeof(BD_ADDR)) == 0) {
            _wudNandPhase = 5;
            break;
        }

        if (memcmp(OSGetAppGamename(), pAppName, 4) != 0 &&
            memcmp(_wudNandWbcInfo.linkKey, zero, sizeof(LINK_KEY)) == 0) {

            _wudNandPhase = 5;
            break;
        }

        memset(_wudNandBufPtr, 0, 0x4B000);
        memset(&_scArray, 0, sizeof(_scArray));
        SCGetBtDeviceInfoArray(&_scArray);

        memcpy(&_scArray.active[4].addr, _wudNandWbcInfo.addr,
               sizeof(BD_ADDR));
        memcpy(&_scArray.active[4].info, &_wudNandWbcInfo.info,
               sizeof(SCDevInfo));
        memcpy(&_scArray.active[4].info.at_0x14, _wudNandWbcInfo.linkKey,
               sizeof(LINK_KEY));


        SCSetBtDeviceInfoArray(&_scArray);
        _wudNandLocked = 1;
        SCFlushAsync(__wudNandFlushCallback);
        break;
    }

    case 5: {
        _wudNandLocked = 1;

        NANDCloseAsync(&_wudNandFileInfo,
                       (NANDAsyncCallback)__wudNandResultCallback,
                       &_wudNandBlock);
        break;
    }

    default: {
        nextState = WUD_STATE_INIT_GET_DEV_INFO;
        break;
    }
    }

    return nextState;
}

static u8 WUDiWaitBTModule(void) {
    WUDCB* p = &_wcb;
    u8 nextState = WUD_STATE_INIT_WAIT_FOR_MODULE;

    p->initWaitDeviceUpFrames--;

    if (BTA_DmIsDeviceUp()) {
        nextState = WUD_STATE_INIT_WAIT_FOR_INITIALIZATION;
    }

    return nextState;
}

static u8 WUDiWaitSCSetup(void) {
    s32 diff = 0;
    u8 nextState = WUD_STATE_INIT_WAIT_FOR_INITIALIZATION;
    s64 time = __OSGetSystemTime();

    diff = 500 - OS_TICKS_TO_MSEC(OS_TICKS_DELTA(time, __OSStartTime));

    if (diff < 0 && SCCheckStatus() != SC_STATUS_BUSY) {
        __wudClearControlBlock();
        nextState = WUD_STATE_INIT_GET_DEV_INFO;

        if (_linkedWBC != 0 && SCGetProductGameRegion() == 0) {
            nextState = WUD_STATE_INIT_GET_WBC_INFO;
            _wudNandLocked = 0;
            _wudNandPhase = 0;
        }
    }

    return nextState;
}

static u8 WUDiInitComplete(void) {
    WUDCB* p = &_wcb;

    OSCancelAlarm(&p->alarm);
    p->libStatus = WUD_LIB_STATUS_1;

    BTA_EnableBluetooth(__wudSecurityEventStackCallback);
    return WUD_STATE_INIT_INITIALIZED;
}

void __wudInitHandler(void) {
    WUDCB* p = &_wcb;

    switch (p->initState) {
    case WUD_STATE_INIT_WAIT_FOR_MODULE: {
        p->initState = WUDiWaitBTModule();
        break;
    }

    case WUD_STATE_INIT_WAIT_FOR_INITIALIZATION: {
        p->initState = WUDiWaitSCSetup();
        break;
    }

    case WUD_STATE_INIT_GET_DEV_INFO: {
        __wudInitDevInfo();
        break;
    }

    case WUD_STATE_INIT_DONE: {
        p->initState = WUDiInitComplete();
        break;
    }

    case WUD_STATE_INIT_GET_WBC_INFO: {
        p->initState = __wudGetDevInfoFromWiiFit();
        break;
    }
    }
}

void __wudInitHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wudInitHandler,
                    _wudHandlerStack + sizeof(_wudHandlerStack));
}

void __wudShutdownFlushCallback(SCStatus status) {

    _wcb.shutdownState = WUD_STATE_SHUTDOWN_DONE;
}

void __wudShutdownHandler(void) {
    switch (_wcb.shutdownState) {
    case WUD_STATE_SHUTDOWN_STORE_SETTINGS: {
        BOOL result = _wudReadNand;

        if (SCCheckStatus() != SC_STATUS_BUSY) {
            result &= SCSetBtDeviceInfoArray(&_scArray);
            result &= SCSetBtCmpDevInfoArray(&_spArray);

            if (result) {
                _wcb.shutdownState = WUD_STATE_SHUTDOWN_FLUSH_SETTINGS;
                SCFlushAsync(__wudShutdownFlushCallback);
            } else {
                _wcb.shutdownState = WUD_STATE_SHUTDOWN_DONE;
            }
        }
        break;
    }

    case WUD_STATE_SHUTDOWN_DONE: {
        OSCancelAlarm(&_wcb.alarm);
        BTA_DisableBluetooth();
        break;
    }
    }
}

void __wudShutdownHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wudShutdownHandler,
                    _wudHandlerStack + sizeof(_wudHandlerStack));
}

void __wudClearControlBlock(void) {
    WUDCB* p = &_wcb;
    int i;


    for (i = 0; i < WUD_MAX_DEV_ENTRY; i++) {
        _dev_handle_to_bda[(u8)i] = NULL;
        _dev_handle_queue_size[(u8)i] = 0;
        _dev_handle_notack_num[(u8)i] = 0;
    }

    p->smpListTail = &p->smpList[WUD_MAX_DEV_ENTRY_FOR_SMP - 1];
    p->smpListHead = &p->smpList[0];

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        p->smpList[i].devInfo =
            &p->smpDevs[WUD_MAX_DEV_ENTRY_FOR_SMP - 1 - i];
        p->smpList[i].prev = i == 0 ? NULL : &p->smpList[i - 1];
        p->smpList[i].next = i == WUD_MAX_DEV_ENTRY_FOR_SMP - 1
                                   ? NULL
                                   : &p->smpList[i + 1];
    }

    p->stdListTail = &p->stdList[WUD_MAX_DEV_ENTRY_FOR_STD - 1];
    p->stdListHead = &p->stdList[0];

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        p->stdList[i].devInfo = &p->stdDevs[i];
        p->stdList[i].prev = i == 0 ? NULL : &p->stdList[i - 1];
        p->stdList[i].next = i == WUD_MAX_DEV_ENTRY_FOR_STD - 1
                                   ? NULL
                                   : &p->stdList[i + 1];
    }

    p->syncState = WUD_STATE_SYNC_START;
    p->linkKeyState = WUD_STATE_LINK_KEY_START;
    p->deleteState = WUD_STATE_DELETE_START;
    p->stackState = WUD_STATE_STACK_START;
    p->initState = WUD_STATE_INIT_START;
    p->shutdownState = WUD_STATE_SHUTDOWN_START;
    p->syncSkipChecks = FALSE;
    p->syncType = WUD_SYNC_TYPE_STANDARD;
    p->syncLoopNum = 1;
    p->connectable = FALSE;
    p->discoverable = FALSE;
    p->libStatus = WUD_LIB_STATUS_0;
    p->pmID = 0;
    p->syncRssi = -65;

    memset(p->hostAddr, 0, sizeof(BD_ADDR));
    memset(p->pairAddr, 0, sizeof(BD_ADDR));

    p->bufferStatus0 = 0;
    p->bufferStatus1 = 0xa;

    WUDiClearDevice();
}

BOOL WUDInit(void) {
    WUDCB* p = &_wcb;

    if (_wudInitialized) {
        return FALSE;
    }


    BTA_Init();
    bta_sys_set_trace_level(__bte_trace_level);
    L2CA_SetTraceLevel(__bte_trace_level);
    SDP_SetTraceLevel(__bte_trace_level);


    p->syncStdCB = NULL;
    p->syncSmpCB = NULL;
    p->clearDevCB = NULL;

    p->hidConnCB = NULL;
    p->hidRecvCB = NULL;

    p->initState = WUD_STATE_INIT_WAIT_FOR_MODULE;
    p->initWaitDeviceUpFrames = 20;

    SCInit();

    if (_linkedWBC != 0 && _initWBC != 0) {
        _initWBC();
    }

    OSCreateAlarm(&p->alarm);
    OSSetPeriodicAlarm(&p->alarm, OSGetTime(), OS_MSEC_TO_TICKS(10),
                       __wudInitHandler0);

    _wudInitialized = TRUE;
    _scFlush = 0;
    return TRUE;
}

void WUDRegisterAllocator(WUDAllocFunc pAllocFunc, WUDFreeFunc pFreeFunc) {
    WUDCB* p = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();

    p->allocFunc = pAllocFunc;
    p->freeFunc = pFreeFunc;

    OSRestoreInterrupts(enabled);
}

void WUDShutdown(BOOL onReconnect) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    int i;
    WUDDevInfoList* pIt;


    // Outer interrupt disable stays live until the end of the function.
    enabled = OSDisableInterrupts();

    if (WUDIsBusy()) {
        OSCancelAlarm(&p->alarm);
    }

    memset(_scArray.devices, 0,
           sizeof(SCBtDeviceInfo) * WUD_MAX_DEV_ENTRY_FOR_STD);

    for (i = 0, pIt = _wcb.stdListHead; pIt != NULL; pIt = pIt->next, i++) {
        WUD_BDCPY(_scArray.devices[i].addr, pIt->devInfo->devAddr);

        memcpy(&_scArray.devices[i].info, &pIt->devInfo->conf,
               sizeof(SCDevInfo));
    }

    _scArray.numRegist = WUDiGetDevNumber();

    memset(&_spArray.regist, 0,
           sizeof(SCBtCmpDevInfo) * WUD_MAX_DEV_ENTRY_FOR_SMP);

    if (onReconnect) {
        for (pIt = _wcb.smpListHead, i = 0; pIt != NULL;
             pIt = pIt->next, i++) {
            WUD_BDCPY(_spArray.regist[i].addr, pIt->devInfo->devAddr);

            memcpy(&_spArray.regist[i].info, &pIt->devInfo->conf,
                   sizeof(SCDevInfo));
            memcpy(&_spArray.regist[i].linkKey, pIt->devInfo->linkKey,
                   sizeof(LINK_KEY));
        }

        _spArray.numRegist = WUDiGetDevSmpNumber();
    } else {
        _spArray.numRegist = 0;
    }

    p->shutdownState = WUD_STATE_SHUTDOWN_STORE_SETTINGS;

    OSCreateAlarm(&p->alarm);
    OSSetPeriodicAlarm(&p->alarm, OSGetTime(), OS_MSEC_TO_TICKS(10),
                       __wudShutdownHandler0);

    p->libStatus = WUD_LIB_STATUS_4;

    OSRestoreInterrupts(enabled);
}

WUDLibStatus WUDGetStatus(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    s8 libStatus = p->libStatus;

    OSRestoreInterrupts(enabled);
    return libStatus;
}

u8 WUDGetBufferStatus(void) {
    WUDCB* p = &_wcb;
    u8 status;
    BOOL enabled = OSDisableInterrupts();

    status = p->bufferStatus1 - p->bufferStatus0;

    OSRestoreInterrupts(enabled);
    return status;
}

void WUDSetSniffMode(BD_ADDR addr, s32 interval) {
    WUDCB* p = &_wcb;
    tBTM_PM_PWR_MD block;

    if (interval > 0) {
        block.mode = BTM_PM_MD_SNIFF;
    } else {
        block.mode = BTM_PM_MD_ACTIVE;
    }

    block.max = interval;
    block.min = interval;
    block.attempt = 1;
    block.timeout = 0;

    BTM_SetPowerMode(p->pmID, addr, &block);
}

WUDSyncDeviceCallback
WUDSetSyncSimpleCallback(WUDSyncDeviceCallback pCallback) {

    WUDCB* p = &_wcb;
    BOOL enabled;
    WUDSyncDeviceCallback pOldCallback;


    enabled = OSDisableInterrupts();

    pOldCallback = p->syncSmpCB;
    p->syncSmpCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

WUDClearDeviceCallback
WUDSetClearDeviceCallback(WUDClearDeviceCallback pCallback) {

    WUDCB* p = &_wcb;
    BOOL enabled;
    WUDClearDeviceCallback pOldCallback;


    enabled = OSDisableInterrupts();

    pOldCallback = p->clearDevCB;
    p->clearDevCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

BOOL __wudStartSyncDevice(u8 syncType, s8 syncLoopNum, u8 target,
                          BOOL syncSkipChecks) {
    WUDCB* p = &_wcb;
    BOOL success = FALSE;
    BOOL enabled;
    u32 libStatus;

    enabled = OSDisableInterrupts();
    libStatus = p->libStatus;
    OSRestoreInterrupts(enabled);

    if (libStatus == WUD_LIB_STATUS_3 && !WUDIsBusy()) {
        enabled = OSDisableInterrupts();

        _wudTarget = target;
        p->syncState = WUD_STATE_SYNC_PREPARE_SEARCH;
        p->syncLoopNum = syncLoopNum;
        p->syncType = syncType;
        p->syncSkipChecks = syncSkipChecks ? TRUE : FALSE;
        p->syncedNum = 0;
        p->waitStartSearchFrames = 50;
        p->waitIncomingFrames = 200;

        OSCreateAlarm(&p->alarm);
        OSSetPeriodicAlarm(&p->alarm, OSGetTime(), OS_MSEC_TO_TICKS(20),
                           __wudSyncHandler0);

        OSRestoreInterrupts(enabled);

        success = TRUE;
    }

    return success;
}

BOOL WUDStartFastSyncSimple(void) {
    return __wudStartSyncDevice(WUD_SYNC_TYPE_SIMPLE, -1, 0, TRUE);
}

BOOL WUDCancelSyncDevice(void) {
    BOOL enabled;
    BOOL success = FALSE;
    WUDCB* p = &_wcb;

    _wudAbortSync = TRUE;
    enabled = OSDisableInterrupts();

    if (p->libStatus == WUD_LIB_STATUS_3) {
        if (p->syncLoopNum != 0) {
            if (p->syncState == WUD_STATE_SYNC_WAIT_FOR_SEARCH_RESULT) {
                BTA_DmSearchCancel();
            }

            p->syncLoopNum = 0;
        }

        success = TRUE;
    }

    OSRestoreInterrupts(enabled);
    return success;
}

BOOL WUDStopSyncSimple(void) {
    BOOL enabled;
    BOOL success = FALSE;
    WUDCB* p = &_wcb;

    enabled = OSDisableInterrupts();

    if (p->libStatus == WUD_LIB_STATUS_3) {
        if (p->syncLoopNum != 0) {
            if (p->syncState == WUD_STATE_SYNC_WAIT_FOR_SEARCH_RESULT) {
                BTA_DmSearchCancel();
            }

            p->syncLoopNum = 0;
        }

        success = TRUE;
    }

    OSRestoreInterrupts(enabled);
    return success;
}

BOOL WUDStartClearDevice(void) {
    WUDCB* p = &_wcb;
    BOOL success;
    BOOL enabled;
    u32 libStatus;

    success = FALSE;
    DEBUGPrint("WUDStartClearDevice()\n");

    enabled = OSDisableInterrupts();
    libStatus = p->libStatus;

    OSRestoreInterrupts(enabled);

    if (libStatus == WUD_LIB_STATUS_3 && !WUDIsBusy()) {
        enabled = OSDisableInterrupts();

        p->deleteState = WUD_STATE_DELETE_DISALLOW_INCOMING;

        OSCreateAlarm(&p->alarm);
        OSSetPeriodicAlarm(&p->alarm, OSGetTime(), OS_MSEC_TO_TICKS(20),
                           __wudDeleteHandler0);

        OSRestoreInterrupts(enabled);

        success = TRUE;
    }

    return success;
}

BOOL WUDSetDisableChannel(s8 afhChannel) {
    int first = 0;
    int last = 0;
    BOOL success = FALSE;
    WUDCB* p = &_wcb;
    BOOL enabled;
    u32 libStatus;
    tBTM_STATUS status;


    if ((u8)afhChannel > 13) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();
    libStatus = p->libStatus;
    OSRestoreInterrupts(enabled);

    if (libStatus == WUD_LIB_STATUS_3) {
        if (!afhChannel) {
            first = 0xFF;
            last = 0xFF;
        } else {
            first = (afhChannel + 1) * 5 - 14;
            last = (afhChannel + 1) * 5 + 14;

            if (first < 0) {
                first = 0;
            }

            if (last > 78) {
                last = 78;
            }
        }

        status = BTM_SetAfhChannels(first, last);

        success = TRUE;
    }

    return success;
}

WUDHidRecvCallback WUDSetHidRecvCallback(WUDHidRecvCallback pCallback) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    WUDHidRecvCallback pOldCallback;


    enabled = OSDisableInterrupts();

    pOldCallback = p->hidRecvCB;
    p->hidRecvCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

WUDHidConnCallback WUDSetHidConnCallback(WUDHidConnCallback pCallback) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    WUDHidConnCallback pOldCallback;


    enabled = OSDisableInterrupts();

    pOldCallback = p->hidConnCB;
    p->hidConnCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

void WUDSetVisibility(u8 disc, u8 conn) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    p->discoverable = disc;
    p->connectable = conn;

    OSRestoreInterrupts(enabled);
    BTA_DmSetVisibility(disc, conn);
}

void __wudModuleRebootCallback(void* p1) {
#pragma unused(p1)

    __wudInitSub();
}

static void WUDiModuleReboot(void) {
    BTM_DeviceReset(__wudModuleRebootCallback);
}

void __wudInstallPatchCallback(tBTM_VSC_CMPL* p1) {
    if ((_wudPatchNum == _wudInstallNum && p1 != NULL) || p1 == NULL) {
        WUDiModuleReboot();
    } else {
        WUDiInstallPatch();
    }
}

static void WUDiInstallPatch(void) {
    u8 buf[WUD_PATCH_BUFFER_SIZE];
    u8 num;

    num = MIN(_wudPatchNum - _wudInstallNum, WUD_MAX_PATCHES);
    buf[offsetof(WUDPatchList, num)] = num;

    memcpy(&buf[offsetof(WUDPatchList, cmds)],
           patch_install.cmds[_wudInstallNum].data, num * sizeof(WUDPatchCmd));

    _wudInstallNum += num;
    BTM_VendorSpecificCommand(BT_VSC_NINTENDO_INSTALL_PATCH,
                              sizeof(num) + num * sizeof(WUDPatchCmd), buf,
                              __wudInstallPatchCallback);
}

void __wudWritePatchCallback(tBTM_VSC_CMPL* p1) {
    if (p1 != NULL) {
        if (_wudPatchSize == (u32)_wudPatchOffset) {
            _wudInstallNum = 0;
            _wudPatchNum = patch_install.num;
            WUDiInstallPatch();
        } else {
            WUDiWritePatch();
        }
    } else {
        WUDiModuleReboot();
    }
}

static void WUDiWritePatch(void) {
    u8 buf[WUD_PATCH_BUFFER_SIZE];
    int i;
    u8 length;

    length = MIN(_wudPatchSize - _wudPatchOffset,
                 WUD_PATCH_BUFFER_SIZE - sizeof(u32));

    for (i = 0; i < (s32)sizeof(u32); i++) {
        buf[i] = (_wudPatchAddress + _wudPatchOffset) >> i * 8;
    }

    for (i = 0; i < (s32)length; i++) {
        buf[(s32)sizeof(u32) + i] =
            patch_binary[sizeof(_wudPatchSize) + sizeof(_wudPatchOffset) +
                         _wudPatchOffset + i];
    }

    _wudPatchOffset += length;
    BTM_VendorSpecificCommand(BT_VSC_NINTENDO_WRITE_PATCH,
                              (s32)sizeof(u32) + length, buf,
                              __wudWritePatchCallback);
}

void __wudRemovePatchCallback(tBTM_VSC_CMPL* p1) {
    if (p1 != NULL) {
        _wudPatchOffset = 0;
        WUDiWritePatch();
    } else {
        WUDiModuleReboot();
    }
}

static void WUDiRemovePatch(void) {
    BTM_VendorSpecificCommand(BT_VSC_NINTENDO_INSTALL_PATCH,
                              sizeof(_wudPatchRemoveCmd), &_wudPatchRemoveCmd,
                              __wudRemovePatchCallback);
}

void __wudSuperPeekPokeCallback(tBTM_VSC_CMPL* p1) {
#pragma unused(p1)

    WUDiRemovePatch();
}

static void WUDiAppendRuntimePatch(void) {
    int i;

    DEBUGPrint("WUDiAppendRuntimePatch()\n");

    _wudPatchSize = 0;
    _wudPatchAddress = 0;

    for (i = 0; i < (int)sizeof(u32); i++) {
        _wudPatchAddress <<= 8;
        _wudPatchAddress += patch_binary[3 - i];

        _wudPatchSize <<= 8;
        _wudPatchSize += patch_binary[7 - i];
    }

    if (__OSInIPL) {
        BTM_VendorSpecificCommand(BT_VSC_NINTENDO_SUPER_PEEK_POKE, 9,
                                  _wudSuperPeekPokeCmd,
                                  __wudSuperPeekPokeCallback);
    } else {
        WUDiRemovePatch();
    }
}

void WUDiGetFirmwareVersion(void) {
    tBTM_VERSION_INFO version;
    BTM_ReadLocalVersion(&version);

    DEBUGPrint("hci_version   : %02x\n", version.hci_version);
    DEBUGPrint("hci_revision  : %04x\n", version.hci_revision);

    DEBUGPrint("lmp_version   : %02x\n", version.lmp_version);
    DEBUGPrint("lmp_subversion: %04x\n", version.lmp_subversion);

    DEBUGPrint("manufacturer  : %04x\n", version.manufacturer);

    DEBUGPrint(" ==> 2045 firmware ver.002.003.014.%d\n",
               version.hci_revision & 0xFFF);

    if ((version.hci_revision & 0xFFF) == 167) {
        WUDiAppendRuntimePatch();
    } else {
        __wudInitSub();
    }
}

void __wudInitSub(void) {
    WUDCB* p = &_wcb;
    int i;
    BOOL enabled;

    char devName[] = "Wii";
    DEV_CLASS devClass = {
        0x00, // No designated Major Service Classes
        0x04, // Major Device Class 4 (Audio/Video)
        0x48  // Minor Device Class 18 (Audio/Video -> Gaming/Toy)
    };

    BTA_DmSetDeviceName(devName);
    BTM_SetDeviceClass(devClass);

    BTM_RegisterForVSEvents(__wudVendorSpecificEventStackCallback);
    BTM_RegisterForDeviceStatusNotif(__wudDeviceStatusEventStackCallback);
    BTM_PmRegister(3, &p->pmID, __wudPowerMangeEventStackCallback);
    BTM_WritePageTimeout(0x8000);
    BTM_SetDefaultLinkPolicy(5);
    BTM_SetDefaultLinkSuperTout(0xc80);

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (p->stdDevs[i].status == 1) {
            WUDiRegisterDevice(p->stdDevs[i].devAddr);
        }
    }

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        if (p->smpDevs[i].status == 1) {
            WUDiRegisterDevice(p->smpDevs[i].devAddr);
        }
    }

    enabled = OSDisableInterrupts();
    p->libStatus = WUD_LIB_STATUS_3;
    _wudReadNand = TRUE;
    OSRestoreInterrupts(enabled);

    WUDSetVisibility(FALSE, TRUE);
}


static u8 remove_patch[] = {0x00};

static u8 install_num = 0;
static u8 patch_num = 0;

static u32 addr = 0;
static s32 offset = 0;
static u32 size = 0;













void WUDiAutoSync(void) {
    WUDCB* p = &_wcb;
    WUDSyncDeviceCallback pSyncCallback;
    BOOL enabled;

    DEBUGPrint("WUDiAutoSync()\n");

    if (!WUDIsBusy()) {
        enabled = OSDisableInterrupts();
        pSyncCallback = p->syncStdCB;
        OSRestoreInterrupts(enabled);

        if (pSyncCallback != NULL) {
            pSyncCallback(WUD_RESULT_SYNC_WAITING, 0);
        } else {
            __wudStartSyncDevice(WUD_SYNC_TYPE_STANDARD, 3, 0, FALSE);
        }
    }
}

void WUDiDeleteAllLinkKeys(void) {
    WUDCB* p = &_wcb;
    WUDClearDeviceCallback pClearCallback;
    s32 result;
    BOOL enabled;

    DEBUGPrint("WUDiDeleteAllLinkKeys()\n");
    enabled = OSDisableInterrupts();

    pClearCallback = p->clearDevCB;

    if (WUDIsBusy()) {
        result = WUD_RESULT_DELETE_BUSY;
    } else {
        result = WUD_RESULT_DELETE_WAITING;
    }

    OSRestoreInterrupts(enabled);

    if (pClearCallback != NULL) {
        pClearCallback(result);
    } else {
        WUDStartClearDevice();
    }
}

void WUDiRegisterDevice(BD_ADDR addr) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    tBTA_STATUS status;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    pInfo = WUDiGetDevInfo(addr);

    status = BTA_DmAddDevice(pInfo->devAddr, pInfo->linkKey, 0, FALSE);

    if (WUD_DEV_NAME_IS_CNT(pInfo->conf.devName) ||
        (WUD_DEV_NAME_IS_WBC(pInfo->conf.devName) && _linkedWBC)) {
        tBTA_HH_DEV_DESCR desc;
        desc.dl_len = sizeof(_wudWiiRemoteDescriptor);
        desc.dsc_list = _wudWiiRemoteDescriptor;

        BTA_HhAddDev(pInfo->devAddr, pInfo->hhAttrMask, pInfo->subclass,
                     pInfo->appID, desc);
    }

    if (pInfo->syncType == 0 || pInfo->syncType == 4 || pInfo->syncType == 2 ||
        pInfo->syncType == 5) {

        p->devNums++;
    } else {
        p->devSmpNums++;
    }

    OSRestoreInterrupts(enabled);
}

void WUDiRemoveDevice(BD_ADDR addr) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    tBTM_STATUS status;
    BOOL enabled = OSDisableInterrupts();


    pInfo = WUDiGetDevInfo(addr);

    if (pInfo != NULL) {


        if (WUD_DEV_NAME_IS_CNT(pInfo->conf.devName) ||
            (WUD_DEV_NAME_IS_WBC(pInfo->conf.devName) &&
             _linkedWBC)) {
            BTA_HhRemoveDev(pInfo->devHandle);
        }

        status = BTA_DmRemoveDevice(pInfo->devAddr);

        if (pInfo->syncType == 0 || pInfo->syncType == 2 ||
            pInfo->syncType == 4 || pInfo->syncType == 5) {
            p->devNums--;
        } else {
            p->devSmpNums--;
        }

        memset(pInfo, 0, sizeof *pInfo);
    }

    OSRestoreInterrupts(enabled);
}

WUDDevInfo* WUDiGetDevInfo(BD_ADDR addr) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    BOOL enabled;
    int i;

    pInfo = NULL;
    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (WUD_BDCMP(p->stdDevs[i].devAddr, addr) == 0) {
            pInfo = &p->stdDevs[i];
            break;
        }
    }

    if (pInfo == NULL) {
        for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
            if (WUD_BDCMP(p->smpDevs[i].devAddr, addr) == 0) {
                pInfo = &p->smpDevs[i];
                break;
            }
        }
    }

    OSRestoreInterrupts(enabled);
    return pInfo;
}

WUDDevInfo* WUDiGetDevInfoIndex(int idx) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    BOOL enabled = OSDisableInterrupts();

    if (idx >= 0 && idx < WUD_MAX_DEV_ENTRY_FOR_STD) {
        pInfo = &p->stdDevs[idx];
    } else {
        pInfo = &p->smpDevs[idx - WUD_MAX_DEV_ENTRY_FOR_STD];
    }

    OSRestoreInterrupts(enabled);
    return pInfo;
}

// First standard entry that is not in use
static WUDDevInfo* WUDiGetUnusedStdDevInfo(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo = NULL;
    int i;

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (p->stdDevs[i].status == 0) {
            DEBUGPrint("new entry index is %d\n", i);
            pInfo = &p->stdDevs[i];
            break;
        }
    }

    return pInfo;
}

static WUDDevInfo* WUDiGetNewSmpDevInfo(void) {
    return _wcb.smpListTail->devInfo;
}

static WUDDevInfo* WUDiGetNewDevInfo(void) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    BOOL enabled = OSDisableInterrupts();

    if (p->syncType == WUD_SYNC_TYPE_STANDARD) {
        pInfo = WUDiGetUnusedStdDevInfo();
    } else {
        pInfo = WUDiGetNewSmpDevInfo();
    }

    OSRestoreInterrupts(enabled);
    return pInfo;
}

void WUDiRemoveDevInfo(BD_ADDR addr) {
    WUDDevInfo* pInfo;
    BOOL enabled;

    pInfo = WUDiGetDevInfo(addr);
    if (pInfo == NULL) {
        return;
    }

    enabled = OSDisableInterrupts();
    memset(pInfo, 0, sizeof(WUDDevInfo));
    OSRestoreInterrupts(enabled);
}

void WUDiClearDevice(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    memset(p->stdDevs, 0, sizeof(p->stdDevs));
    memset(p->smpDevs, 0, sizeof(p->smpDevs));

    p->devNums = 0;
    p->devSmpNums = 0;
    p->connectedNum = 0;
    p->linkedNum = 0;
    p->syncedNum = 0;

    OSRestoreInterrupts(enabled);
}

u8 WUDiGetDevNumber(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    u8 num = p->devNums;

    OSRestoreInterrupts(enabled);
    return num;
}

u8 WUDiGetDevSmpNumber(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    u8 num = p->devSmpNums;

    OSRestoreInterrupts(enabled);
    return num;
}

u8 WUDiGetConnNumber(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    u8 num = p->connectedNum;

    OSRestoreInterrupts(enabled);
    return num;
}

u8 WUDiGetLinkNum(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 num = _wcb.linkedNum;

    OSRestoreInterrupts(enabled);
    return num;
}

void WUDiMoveTopSmpDevInfoPtr(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        if (WUD_BDCMP(p->smpList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        if (WUD_BDCMP(p->smpListHead->devInfo->devAddr,
                      p->smpList[i].devInfo->devAddr) == 0) {
            break;
        }

        p->smpList[i].prev->next = p->smpList[i].next;

        if (WUD_BDCMP(p->smpListTail->devInfo->devAddr,
                      p->smpList[i].devInfo->devAddr) == 0) {
            p->smpListTail = p->smpList[i].prev;
        } else {
            p->smpList[i].next->prev = p->smpList[i].prev;
        }

        p->smpList[i].next = p->smpListHead;
        p->smpListHead->prev = &p->smpList[i];
        p->smpListHead = &p->smpList[i];

        p->smpList[i].prev = NULL;

        break;
    }

    OSRestoreInterrupts(enabled);
}

void WUDiMoveBottomSmpDevInfoPtr(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        if (WUD_BDCMP(p->smpList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        if (WUD_BDCMP(p->smpListTail->devInfo->devAddr,
                      p->smpList[i].devInfo->devAddr) == 0) {
            break;
        }

        p->smpList[i].next->prev = p->smpList[i].prev;

        if (WUD_BDCMP(p->smpListHead->devInfo->devAddr,
                      p->smpList[i].devInfo->devAddr) == 0) {
            p->smpListHead = p->smpList[i].next;
        } else {
            p->smpList[i].prev->next = p->smpList[i].next;
        }

        p->smpList[i].prev = p->smpListTail;
        p->smpListTail->next = &p->smpList[i];
        p->smpListTail = &p->smpList[i];

        p->smpList[i].next = NULL;

        break;
    }

    OSRestoreInterrupts(enabled);
}

WUDDevInfo* WUDiGetRemoveSmpDevice(void) {
    return _wcb.smpListTail->devInfo;
}

void WUDiMoveTopOfDisconnectedSmpDevice(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    int i;
    BOOL enabled;
    WUDDevInfoList* pIt;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
        if (WUD_BDCMP(p->smpList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        for (pIt = p->smpListHead; pIt; pIt = pIt->next) {
            if (WUD_BDCMP(pIt->devInfo->devAddr, pInfo->devAddr) == 0) {
                continue;
            }

            if (pIt->devInfo->status != 1 && pIt->devInfo->status != 0) {
                continue;
            }

            if (WUD_BDCMP(p->smpListHead->devInfo->devAddr,
                          p->smpList[i].devInfo->devAddr) == 0) {
                if (pIt == p->smpListHead->next) {
                    break;
                }

                p->smpListHead = p->smpList[i].next;
            } else {
                p->smpList[i].prev->next = p->smpList[i].next;
            }

            p->smpList[i].next->prev = p->smpList[i].prev;

            if (pIt != p->smpListHead) {
                p->smpList[i].prev = pIt->prev;
                p->smpList[i].next = pIt;

                pIt->prev->next = &p->smpList[i];
                pIt->prev = &p->smpList[i];
            } else {
                p->smpList[i].prev = pIt;
                p->smpList[i].next = pIt->next;

                pIt->next->prev = &p->smpList[i];
                pIt->next = &p->smpList[i];
            }

            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

void WUDiMoveTopStdDevInfoPtr(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (WUD_BDCMP(p->stdList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        if (WUD_BDCMP(p->stdListHead->devInfo->devAddr,
                      p->stdList[i].devInfo->devAddr) == 0) {
            break;
        }

        p->stdList[i].prev->next = p->stdList[i].next;

        if (WUD_BDCMP(p->stdListTail->devInfo->devAddr,
                      p->stdList[i].devInfo->devAddr) == 0) {
            p->stdListTail = p->stdList[i].prev;
        } else {
            p->stdList[i].next->prev = p->stdList[i].prev;
        }

        p->stdList[i].next = p->stdListHead;
        p->stdListHead->prev = &p->stdList[i];
        p->stdListHead = &p->stdList[i];

        p->stdList[i].prev = NULL;

        break;
    }

    OSRestoreInterrupts(enabled);
}

void WUDiMoveBottomStdDevInfoPtr(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (WUD_BDCMP(p->stdList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        if (WUD_BDCMP(p->stdListTail->devInfo->devAddr,
                      p->stdList[i].devInfo->devAddr) == 0) {
            break;
        }

        p->stdList[i].next->prev = p->stdList[i].prev;

        if (WUD_BDCMP(p->stdListHead->devInfo->devAddr,
                      p->stdList[i].devInfo->devAddr) == 0) {
            p->stdListHead = p->stdList[i].next;
        } else {
            p->stdList[i].prev->next = p->stdList[i].next;
        }

        p->stdList[i].prev = p->stdListTail;
        p->stdListTail->next = &p->stdList[i];
        p->stdListTail = &p->stdList[i];

        p->stdList[i].next = NULL;

        break;
    }

    OSRestoreInterrupts(enabled);
}

WUDDevInfo* WUDiGetRemoveStdDevice(void) {
    return _wcb.stdListTail->devInfo;
}

void WUDiMoveTopOfDisconnectedStdDevice(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    int i;
    BOOL enabled;
    WUDDevInfoList* pIt;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (WUD_BDCMP(p->stdList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        for (pIt = p->stdListHead; pIt; pIt = pIt->next) {
            if (WUD_BDCMP(pIt->devInfo->devAddr, pInfo->devAddr) == 0) {
                continue;
            }

            // Only a connected balance board lets a standard device pass.
            if (pIt->devInfo->status != 1 && pIt->devInfo->status != 0) {
                if (WUD_DEV_NAME_IS_CNT(pIt->devInfo->conf.devName)) {
                    continue;
                }

                if (_linkedWBC == 0) {
                    continue;
                }
            }

            if (WUD_BDCMP(p->stdListHead->devInfo->devAddr,
                          p->stdList[i].devInfo->devAddr) == 0) {
                if (pIt == p->stdListHead->next) {
                    break;
                }

                p->stdListHead = p->stdList[i].next;
            } else {
                p->stdList[i].prev->next = p->stdList[i].next;
            }

            p->stdList[i].next->prev = p->stdList[i].prev;

            if (pIt != p->stdListHead) {
                p->stdList[i].prev = pIt->prev;
                p->stdList[i].next = pIt;

                pIt->prev->next = &p->stdList[i];
                pIt->prev = &p->stdList[i];
            } else {
                p->stdList[i].prev = pIt;
                p->stdList[i].next = pIt->next;

                pIt->next->prev = &p->stdList[i];
                pIt->next = &p->stdList[i];
            }

            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

void WUDiMoveTopOfUnusedStdDevice(WUDDevInfo* pInfo) {
    WUDCB* p = &_wcb;
    int i;
    BOOL enabled;
    WUDDevInfoList* pIt;

    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_STD; i++) {
        if (WUD_BDCMP(p->stdList[i].devInfo->devAddr, pInfo->devAddr) != 0) {
            continue;
        }

        for (pIt = p->stdListHead; pIt; pIt = pIt->next) {
            if (WUD_BDCMP(pIt->devInfo->devAddr, pInfo->devAddr) == 0) {
                continue;
            }

            if (pIt->devInfo->status != 0 && pIt != p->stdListTail) {
                continue;
            }

            if (WUD_BDCMP(p->stdListHead->devInfo->devAddr,
                          p->stdList[i].devInfo->devAddr) == 0) {
                if (pIt == p->stdListHead->next) {
                    break;
                }

                p->stdListHead = p->stdList[i].next;
            } else {
                p->stdList[i].prev->next = p->stdList[i].next;
            }

            p->stdList[i].next->prev = p->stdList[i].prev;

            if (pIt == p->stdListTail && pIt->devInfo->status != 0) {
                p->stdList[i].prev = pIt;
                p->stdList[i].next = NULL;

                pIt->next = &p->stdList[i];
                p->stdListTail = &p->stdList[i];
            } else if (pIt != p->stdListHead) {
                p->stdList[i].prev = pIt->prev;
                p->stdList[i].next = pIt;

                pIt->prev->next = &p->stdList[i];
                pIt->prev = &p->stdList[i];
            } else {
                p->stdList[i].prev = pIt;
                p->stdList[i].next = pIt->next;

                pIt->next->prev = &p->stdList[i];
                pIt->next = &p->stdList[i];
            }

            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

BOOL WUDIsBusy(void) {
    WUDCB* p = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();

    if (p->syncState == WUD_STATE_SYNC_START &&
        p->deleteState == WUD_STATE_DELETE_START &&
        p->stackState == WUD_STATE_STACK_INITIALIZED &&
        p->initState == WUD_STATE_INIT_INITIALIZED) {

        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    OSRestoreInterrupts(enabled);
    return TRUE;
}

void __wudCleanupStackCallback(s32 result) {
    WUDCB* p = &_wcb;

    if (result == 0) {
        _wudInitialized = 0;
        p->libStatus = 0;
    } else {
    }
}

void __wudSecurityEventStackCallback(tBTA_DM_SEC_EVT event,
                                     tBTA_DM_SEC* pData) {
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    BOOL enabled;


    switch (event) {
    case BTA_DM_ENABLE_EVT: {
        tBTA_DM_ENABLE* pEnable = &pData->enable;

        WUD_BDCPY(p->hostAddr, pEnable->bd_addr);


        BTA_HhEnable(BTA_SEC_AUTHENTICATE, WUDiHidHostEventCallback);
        p->stackState = WUD_STATE_STACK_GET_STORED_LINK_KEY;

        OSCreateAlarm(&p->alarm);
        OSSetPeriodicAlarm(&p->alarm, OSGetTime(), OS_MSEC_TO_TICKS(10),
                           __wudStackHandler0);
        p->libStatus = WUD_LIB_STATUS_2;
        break;
    }

    case BTA_DM_DISABLE_EVT: {
        BTA_CleanUp((BTA_CleanUpCallback)__wudCleanupStackCallback);
        break;
    }

    case BTA_DM_PIN_REQ_EVT: {
        BD_ADDR pin;
        BD_ADDR_PTR pAddr;


        pAddr =
            p->syncType == WUD_SYNC_TYPE_STANDARD ? p->hostAddr
                                                  : pData->pin_req.bd_addr;

        if (_wudDiscWork.syncType == 4) {
            WUDiRemoveDevice(_wudDiscWork.devAddr);
            btm_remove_acl(_wudDiscWork.devAddr);
        }

        _wudDiscWork.UNK_0x5A = 1;

        enabled = OSDisableInterrupts();
        pin[0] = pAddr[BD_ADDR_LEN - 1];
        pin[1] = pAddr[BD_ADDR_LEN - 2];
        pin[2] = pAddr[BD_ADDR_LEN - 3];
        pin[3] = pAddr[BD_ADDR_LEN - 4];
        pin[4] = pAddr[BD_ADDR_LEN - 5];
        pin[5] = pAddr[BD_ADDR_LEN - 6];
        OSRestoreInterrupts(enabled);

        BTA_DmPinReply(pData->pin_req.bd_addr, TRUE, BD_ADDR_LEN, pin);
        break;
    }

    case BTA_DM_AUTH_CMPL_EVT: {
        tBTA_DM_AUTH_CMPL* pAuthCmpl = &pData->auth_cmpl;


        // clang-format off
        // clang-format on


        if (pAuthCmpl->key_type != HCI_LKEY_TYPE_COMBINATION) {
            pInfo = WUDiGetDevInfo(pAuthCmpl->bd_addr);

            if (WUD_BDCMP(_wudDiscWork.devAddr, pAuthCmpl->bd_addr) == 0) {
                _wudDiscWork.status = 0xC;

                if (pInfo == NULL) {
                    pInfo = &_wudDiscWork;
                }
            }

            memcpy(pInfo->linkKey, pAuthCmpl->key, LINK_KEY_LEN);
        }
        break;
    }

    case BTA_DM_AUTHORIZE_EVT: {
        break;
    }

    case BTA_DM_LINK_UP_EVT: {
        tBTA_DM_LINK_UP* pLinkUp = &pData->link_up;


        pInfo = WUDiGetDevInfo(pLinkUp->bd_addr);
        if (pInfo == NULL &&
            WUD_BDCMP(pLinkUp->bd_addr, _wudDiscWork.devAddr) == 0) {
            pInfo = &_wudDiscWork;
        }

        if (pInfo == NULL || _WUDGetLinkNumber() == WUD_MAX_CHANNELS) {
            btm_remove_acl(pLinkUp->bd_addr);

            DEBUGPrint("%s --> %02x:%02x:%02x:%02x:%02x:%02x\n",
                       pInfo == NULL ? "not paired" : "4 links exist",
                       pLinkUp->bd_addr[0], pLinkUp->bd_addr[1],
                       pLinkUp->bd_addr[2], pLinkUp->bd_addr[3],
                       pLinkUp->bd_addr[4], pLinkUp->bd_addr[5]);
            break;
        }

        pInfo->status = pInfo->status == 2 ? 0xC : 3;
        p->linkedNum++;
        break;
    }

    case BTA_DM_LINK_DOWN_EVT: {
        tBTA_DM_LINK_DOWN* pLinkDown = &pData->link_down;


        pInfo = WUDiGetDevInfo(pLinkDown->bd_addr);

        if (pInfo != NULL) {
            pInfo->status = 1;
            p->linkedNum--;

            if (WUD_BDCMP(_wudDiscWork.devAddr, pLinkDown->bd_addr) == 0) {
                p->syncState = WUD_STATE_SYNC_ERROR;
            }

            if (pLinkDown->status == HCI_ERR_PEER_POWER_OFF) {
                u8 i;

                for (i = 0; i < 4; i++) {
                    if (WUD_BDCMP(_scArray.devices[i + 10].addr,
                                  pLinkDown->bd_addr) == 0) {

                        memset(&_scArray.devices[i + 10], 0,
                               sizeof(SCBtDeviceInfo));
                        _scFlush = TRUE;
                    }
                }
            }
        } else if (WUD_BDCMP(_wudDiscWork.devAddr, pLinkDown->bd_addr) == 0) {
            p->syncState = WUD_STATE_SYNC_ERROR;
            p->linkedNum--;
        } else {
        }

        if (p->linkedNum >= 0xFA) {
            OSReport("WARNING: link num count is reset.\n");
            p->linkedNum = 0;
        }
        break;
    }

    case BTA_DM_SIG_STRENGTH_EVT: {
        break;
    }

    case BTA_DM_BUSY_LEVEL_EVT: {
        break;
    }
    }
}

void __wudSearchEventStackCallback(tBTA_DM_SEARCH_EVT event,
                                   tBTA_DM_SEARCH* pData) {
    s32 timeout;

    switch (event) {
    case BTA_DM_INQ_RES_EVT: {
        tBTA_DM_INQ_RES* pResp = &pData->inq_res;

        _wudDiscRssi = pResp->rssi;

        if (_wcb.syncSkipChecks == TRUE ||
            (_wcb.syncSkipChecks == FALSE &&
             WUDiGetLinkNum() < WUD_MAX_CHANNELS - 1)) {

            timeout = 0x1900;
        } else {
            timeout = 0x8000;
        }

        BTM_WritePageTimeout(timeout);
        break;
    }

    case BTA_DM_INQ_CMPL_EVT: {
        break;
    }

    case BTA_DM_DISC_RES_EVT: {
        tBTA_DM_DISC_RES* dmDiscRes = &pData->disc_res;

        WUD_BDCPY(_wudDiscResp.devAddr, dmDiscRes->bd_addr);
        memcpy(_wudDiscResp.devName, dmDiscRes->bd_name,
               sizeof(_wudDiscResp.devName));

        _wudDiscResp.services = dmDiscRes->services;
        _wudDiscNumResps++;

        break;
    }

    case BTA_DM_DISC_CMPL_EVT: {

        _wcb.syncState = WUD_STATE_SYNC_CHECK_SEARCH_RESULT;
        break;
    }

    case BTA_DM_SEARCH_CANCEL_CMPL_EVT: {

        BTM_VendorSpecificCommand(BT_VSC_NINTENDO_WRITE_PATCH, 0x1C,
                                  _wudResetAuthCountCmd, NULL);

        _wudDiscNumResps = 0;
        memset(&_wudDiscResp, 0, sizeof(WUDDiscResp));

        _wcb.syncState = WUD_STATE_SYNC_CHECK_SEARCH_RESULT;
        break;
    }

    default: {
        break;
    }
    }
}

// Vendor-specific event dispatch from the BT stack (pairing, key delete, SI status).
void __wudVendorSpecificEventStackCallback(UINT8 len, UINT8* pData) {
#pragma unused(len)

    u8 event = pData[0];
    WUDCB* p = &_wcb;

    switch (event) {
    case WUD_VSE_INITIATE_PAIRING: {
        DEBUGPrint("VSE:- INITIATE_PAIRING\n");
        WUDiAutoSync();
        break;
    }

    case WUD_VSE_DELETE_ALL_KEYS: {
        DEBUGPrint("VSE:- DELETE_ALL_KEYS\n");
        WUDiDeleteAllLinkKeys();
        break;
    }

    case WUD_VSE_SI_PORT_STATUS: {
        DEBUGPrint("VSE:- SI_PORT_STATUS  status = %d\n", pData[1]);
        p->serialPortStatus = pData[1];
        break;
    }

    case WUD_VSE_WATCH_DOG_RESET_HW: {
        DEBUGPrint("VSE:- WATCH_DOG_RESET  HW error = %d\n", pData[1]);
        OSPanic("WUD.c", 5387, "MODULE FATAL ERROR\n");
        break;
    }
    }
}

void __wudDeviceStatusEventStackCallback(tBTM_DEV_STATUS status) {


    if (status == BTM_DEV_STATUS_CMD_TOUT) {
        OSReport("---- WARNING: USB FATAL ERROR! ----\n");
    }
}

void __wudLinkKeyEventStackCallback(void* p1) {
    tBTM_BD_ADDR_LINK_KEY_PAIR* pPair;
    WUDCB* p = &_wcb;
    WUDDevInfo* pInfo;
    int i;

    tBTM_STORED_LINK_KEYS_EVT* pData = p1;
    tBTM_READ_STORED_LINK_KEY_COMPLETE* pRead;
    tBTM_WRITE_STORED_LINK_KEY_COMPLETE* pWrite;
    tBTM_DELETE_STORED_LINK_KEY_COMPLETE* pDelete;
    tBTM_RETURN_LINK_KEYS_EVT* pReturn;

    switch (pData->event) {
    case BTM_CB_EVT_RETURN_LINK_KEYS: {
        pReturn = p1;

        DEBUGPrint("BTM_CB_EVT_RETURN_LINK_KEYS\n");

        pPair = (tBTM_BD_ADDR_LINK_KEY_PAIR*)(pReturn + 1);
        i = 0;

        while (i < pReturn->num_keys) {
            pInfo = WUDiGetDevInfo(pPair->bd_addr);

            if (pInfo == NULL) {
                DEBUGPrint("this device is not stored in NAND\n");

                pInfo = WUDiGetNewDevInfo();

                if (pInfo == NULL) {
                    for (i = 0; i < WUD_MAX_DEV_ENTRY_FOR_SMP; i++) {
                        if (p->smpDevs[i].status == 0) {
                            pInfo = &p->smpDevs[i];
                            break;
                        }
                    }
                }

                if (pInfo) {
                    pInfo->UNK_0x5C = 1;
                    pInfo->status = 1;

                    WUD_BDCPY(pInfo->devAddr, pPair->bd_addr);
                    memcpy(pInfo->linkKey, pPair->link_key, LINK_KEY_LEN);
                }
            } else {
                WUD_BDCPY(pInfo->devAddr, pPair->bd_addr);
                memcpy(pInfo->linkKey, pPair->link_key, LINK_KEY_LEN);

                if (pInfo->UNK_0x5C == 2) {
                    pInfo->UNK_0x5C = 3;
                }

                WUD_BDCPY(p->pairAddr, pPair->bd_addr);
            }

            pPair++;
            i++;
        }

        break;
    }

    case BTM_CB_EVT_READ_STORED_LINK_KEYS: {
        pRead = p1;

        DEBUGPrint("BTM_CB_EVT_READ_STORED_LINK_KEYS\n");
        DEBUGPrint("  status: %d  max_keys: %d  num_keys: %d\n", pRead->status,
                   pRead->max_keys, pRead->read_keys);

        p->linkKeyState = WUD_STATE_LINK_KEY_START;
        break;
    }

    case BTM_CB_EVT_WRITE_STORED_LINK_KEYS: {
        pWrite = p1;

        DEBUGPrint("BTM_CB_EVT_WRITE_STORED_LINK_KEYS\n");
        DEBUGPrint("  status: %d  num_keys: %d\n", pWrite->status,
                   pWrite->num_keys);

        p->linkKeyState = WUD_STATE_LINK_KEY_START;
        break;
    }

    case BTM_CB_EVT_DELETE_STORED_LINK_KEYS: {
        pDelete = p1;

        DEBUGPrint("BTM_CB_EVT_DELETE_STORED_LINK_KEYS\n");
        DEBUGPrint("  status: %d  num_keys: %d\n", pDelete->status,
                   pDelete->num_keys);

        if (pDelete->num_keys == 0) {
            DEBUGPrint("WARNING: no entry is deleted\n");
        }

        p->linkKeyState = WUD_STATE_LINK_KEY_START;
        break;
    }

    default: {
        OSPanic("WUD.c", 5544, "Unknown event\n");
        break;
    }
    }
}

void __wudPowerMangeEventStackCallback(BD_ADDR addr, tBTM_PM_STATUS status,
                                       UINT16 value, UINT8 hciStatus) {
#pragma unused(value)

    WUDDevInfo* pInfo;


    pInfo = WUDiGetDevInfo(addr);
    if (pInfo == NULL) {
        if (memcmp(_wudDiscWork.devAddr, addr, sizeof(BD_ADDR)) == 0) {
            pInfo = &_wudDiscWork;
        } else {

            return;
        }
    }

    switch (status) {
    case BTM_PM_STS_ACTIVE:
        pInfo->status = 8;
        break;

    case BTM_PM_STS_SNIFF:
        pInfo->status = 9;
        break;
    }

}

BD_ADDR_PTR _WUDGetDevAddr(UINT8 handle) {
    BD_ADDR_PTR pAddr;
    BOOL enabled = OSDisableInterrupts();

    if (handle < WUD_MAX_DEV_ENTRY) {
        pAddr = _dev_handle_to_bda[handle];

    } else {
        pAddr = NULL;
    }

    OSRestoreInterrupts(enabled);
    return pAddr;
}

u16 _WUDGetQueuedSize(s8 handle) {
    u16 queuedSize;
    BOOL enabled = OSDisableInterrupts();

    if ((u8)handle <= WUD_MAX_DEV_ENTRY - 1) {
        queuedSize = _dev_handle_queue_size[(u8)handle];

    } else {
        queuedSize = 0;
    }

    OSRestoreInterrupts(enabled);
    return queuedSize;
}

u16 _WUDGetNotAckedSize(s8 handle) {
    u16 notAckedSize;
    BOOL enabled = OSDisableInterrupts();

    if ((u8)handle <= WUD_MAX_DEV_ENTRY - 1) {
        notAckedSize = _dev_handle_notack_num[(u8)handle];
    } else {
        notAckedSize = 0;
    }

    OSRestoreInterrupts(enabled);
    return notAckedSize;
}

u8 _WUDGetLinkNumber(void) {
    WUDCB* p = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    u8 num = p->linkedNum;

    OSRestoreInterrupts(enabled);
    return num;
}

WUDDevInfo* WUDiGetDiscoverDevice(void) { return &_wudDiscWork; }

void WUDSetDeviceHistory(u32 idx, BD_ADDR_PTR addr) {
    if (addr == NULL) {
        memset(&_scArray.regist[idx + 10], 0, sizeof(SCBtDeviceInfo));
    } else {
        memcpy(&_scArray.regist[idx + 10].addr, addr, sizeof(BD_ADDR));
    }

    _scFlush = 1;
}

BOOL WUDIsLatestDevice(u32 idx, BD_ADDR_PTR addr) {
    if (addr == NULL) {
        return FALSE;
    }

    return memcmp(&_scArray.regist[idx + 10].addr, addr, sizeof(BD_ADDR)) == 0;
}

void WUDUpdateSCSetting(void) {
    if (_scFlush) {
        if (SCSetBtDeviceInfoArray(&_scArray)) {
            SCFlushAsync(NULL);
            _scFlush = FALSE;
        }
    }
}

void WUDiSetDevAddrForHandle(u8 handle, BD_ADDR_PTR addr) { _dev_handle_to_bda[handle] = addr; }

BD_ADDR_PTR WUDiGetDevAddrForHandle(u8 handle) {
    return _dev_handle_to_bda[handle & 0xFF];
}

void WUDiSetQueueSizeForHandle(u8 handle, u16 size) {
    _dev_handle_queue_size[handle] = size;
}

void WUDiSetNotAckNumForHandle(u8 handle, u16 notAckNum) {
    _dev_handle_notack_num[handle] = notAckNum;
}
