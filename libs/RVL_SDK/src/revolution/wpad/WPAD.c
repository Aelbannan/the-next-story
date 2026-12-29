#include <revolution/BTE.h>
#include <revolution/IPC.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/WPAD.h>
#include <revolution/WPAD/WPADInternal.h>
#include <revolution/WUD.h>

#include <string.h>

#define DPD_CONFIG1_SIZE 9
#define DPD_CONFIG2_SIZE 2
#define SPK_CONFIG_SIZE 7

#define RECONNECT_WAIT 50

#define IS_MOTION_PLUS(type)                                                   \
    ((type) == WPAD_DEV_MOTION_PLUS || (type) == WPAD_DEV_MPLS_PT_FS ||        \
     (type) == WPAD_DEV_MPLS_PT_CLASSIC || (type) == WPAD_DEV_MPLS_PT_UNKNOWN)

// Words of a number of the certification that are read from the MotionPlus
#define CERT_PARAM_SIZE 64
#define CERT_PARAM_BLOCK_SIZE 64

const char* __WPADVersion =
    "<< RVL_SDK - WPAD \trelease build: Aug 23 2010 19:49:06 (0x4302_145) >>";

OSAlarm _wpadManageAlarm;
WPADCB* __rvl_p_wpadcb[WPAD_MAX_CONTROLLERS];
u8 __wpadManageHandlerStack[0x1000] ALIGN(32);
s8 _wpadHandle2PortTable[WUD_MAX_DEV_ENTRY];
WPADCB __rvl_wpadcb[WPAD_MAX_CONTROLLERS];

u8 _wpadGameType;
const char* _wpadGameCode;
u8 _wpadSleepTime;
u8 _wpadDpdSense;
u8 _wpadSensorBarPos;
u32 _wpadRumbleFlag;
u8 _wpadSpeakerVol;
u8 _wpadSCSetting;
u8 _wpadShutdownFlag;
s8 _wpadAfhChannel;
u8 _wpadIsUsedChannel[WPAD_MAX_CONTROLLERS];
s8 _wpadInfoResult[WPAD_MAX_CONTROLLERS]; // results of WPADGetInfo
BOOL _wpadInitialized;
BOOL _wpadUsedCallback;
// _enabledWBC and _wpadWBCInit are named after WPADIsEnabledWBC and the variables beside them.
BOOL _enabledWBC;
BOOL _enabledBLK;
BOOL _enabledTBL;
BOOL _enabledTKO;
BOOL _enabledDRM;
BOOL _enabledGTR;
BOOL _enabledTRN;
BOOL _enabledVSM;
void (*_wpadWBCInit)(void);
void (*_wpadBLKInit)(void);
void (*_wpadTBLInit)(void);
void (*_wpadTKOInit)(void);
void (*_wpadDRMInit)(void);
void (*_wpadGTRInit)(void);
void (*_wpadTRNInit)(void);
void (*_wpadVSMInit)(void);
s32 _wpadReconnectWait;
BOOL _wpadStartup;
u8 _wpadRumbleCnt[WPAD_MAX_CONTROLLERS];
u8 _wpadExtCnt[WPAD_MAX_CONTROLLERS];
u16 _wpadAfhCnt;
u8 _wpadCheckCnt;
u16 _wpadSenseCnt;
u8 _wpadRegisterShutdownFunc;

s32 _wpadOnReconnect = -1;

// Accelerometer, pointer, extension, MotionPlus
static u16 _wpad_diff_count_threshold[4] = {6, 4, 6, 12};
static u16 _wpad_hyst_count_threshold[4] = {30, 30, 30, 30};

// Numbers of the MotionPlus certification
static const WPADMPCertNum certn = {
    16,         0xA3DC5F11, 0x1B2EC797, 0xAC9657B8, 0xCBEB788D, 0x991EF8B8,
    0x70CAA54E, 0x071CE896, 0x63252CD0, 0xFD8B6316, 0x9E835020, 0xBF9ED1EF,
    0x0F870932, 0xBC88B819, 0xAF2C02E5, 0x657BBFB9, 0x81194F1C, 0,
};
static const WPADMPCertNum certv = {
    16,         0x99D2071A, 0x8D823A01, 0x4C50A978, 0xD8A5BFFF, 0x4CAF5CE8,
    0x13A71CBA, 0x6FCFF21B, 0x8C5399BF, 0x8896982D, 0xCB6EC891, 0x6BA136DA,
    0x25B8F224, 0x8F0F42C0, 0x15EA9941, 0xFDD1903E, 0x1AF308B6, 0,
};

static BOOL OnShutdown(BOOL final, u32 event);
static s8 __GetCmdNumber(const WPADCommandQueue* pQueue);
static s32 WPADiGetStatus(s32 chan);
static void WPADiDisconnect(s32 chan);
static void __wpadReceiveCallback(UINT8 devHandle, UINT8* pReport, UINT16 len);
static void __wpadConnectionCallback(WUDDevInfo* pInfo, u8 open);
static void __wpadMplsCallback(s32 chan, s32 status);
static void __wpadCertWork(s32 chan);

static OSShutdownFunctionInfo ShutdownFunctionInfo = {OnShutdown, 127};

static void* __wpadNoAlloc(u32 size) {
    return NULL;
}

static BOOL __wpadNoFree(void* pBlock) {
    return FALSE;
}

BOOL WPADIsEnabledVSM(void) {
    return _enabledVSM;
}

BOOL WPADIsEnabledTRN(void) {
    return _enabledTRN;
}

BOOL WPADIsEnabledGTR(void) {
    return _enabledGTR;
}

BOOL WPADIsEnabledDRM(void) {
    return _enabledDRM;
}

BOOL WPADIsEnabledTKO(void) {
    return _enabledTKO;
}

BOOL WPADIsEnabledTBL(void) {
    return _enabledTBL;
}

BOOL WPADIsEnabledBLK(void) {
    return _enabledBLK;
}

BOOL WPADIsEnabledWBC(void) {
    return _enabledWBC;
}

// The library of the Balance Checker replaces these functions
s32 WBCSetupCalibration(void) {
    return 0;
}

s32 WBCGetCalibrationStatus(void) {
    return 0;
}

s32 WBCGetBatteryLevel(u8 battery) {
    return 0;
}

s32 WBCReadDummy(WPADBLStatus* pStatus, f64* pWeight, s32 count) {
    return -1;
}

s32 WBCSetZEROPointDummy(f64* pWeight, s32 count) {
    return -1;
}

s32 WBCGetTGCWeightDummy(f64 average, f64* pWeight, WPADBLStatus* pStatus) {
    return -1;
}

static BOOL OnShutdown(BOOL final, u32 event) {
    WUDLibStatus status = WUDGetStatus();
    BOOL shutdown;
    int i;
    BOOL enabled;

    if (final || status == WUD_LIB_STATUS_0) {
        return TRUE;
    }

    if (status == WUD_LIB_STATUS_4 || status == WUD_LIB_STATUS_1 ||
        status == WUD_LIB_STATUS_2) {
        return FALSE;
    }

    if (WUDIsBusy()) {
        WUDCancelSyncDevice();
        return FALSE;
    }

    switch (event) {
    case OS_SD_EVENT_FATAL:
        WUDRegisterAllocator(__wpadNoAlloc, __wpadNoFree);

        // FALLTHROUGH
    case OS_SD_EVENT_SHUTDOWN:
    case OS_SD_EVENT_3:
        shutdown = TRUE;
        break;

    case OS_SD_EVENT_1:
    case OS_SD_EVENT_RESTART:
    case OS_SD_EVENT_LAUNCH_APP:
        shutdown = FALSE;
        break;

    case OS_SD_EVENT_RETURN_TO_MENU:
        shutdown = __OSIsReturnToIdle != FALSE;
        break;
    }

    if (shutdown) {
        enabled = OSDisableInterrupts();

        if (_wpadShutdownFlag) {
            OSRestoreInterrupts(enabled);
        } else {
            _wpadShutdownFlag = TRUE;
            WUDSetVisibility(FALSE, FALSE);

            for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                WUDSetDeviceHistory(i, NULL);
            }

            OSCancelAlarm(&_wpadManageAlarm);
            WUDSetHidRecvCallback(NULL);
            WUDShutdown(FALSE);
            OSRestoreInterrupts(enabled);
        }
    } else {
        enabled = OSDisableInterrupts();

        if (!_wpadStartup) {
            OSRestoreInterrupts(enabled);
        } else if (_wpadShutdownFlag) {
            OSRestoreInterrupts(enabled);
        } else {
            _wpadShutdownFlag = TRUE;
            _wpadOnReconnect = TRUE;
            OSRestoreInterrupts(enabled);
        }
    }

    return FALSE;
}

// Wakes the thread that waits in WPADGetInfo
static void __wpadSyncCallback(s32 chan, s32 result) {
    _wpadInfoResult[chan] = result;
    OSWakeupThread(&__rvl_p_wpadcb[chan]->threadQueue);
}

static s32 __wpadSendDataSub(s32 chan, WPADCommand command) {
    BOOL enabled;
    BOOL rumble;
    s8 devHandle;
    WPADCB* p;
    UINT8 reportID;
    BT_HDR* pBuffer;
    u8* pRptData;
    s32 status;
    u8* pCmdData;
    UINT16 len;

    p = __rvl_p_wpadcb[chan];
    reportID = command.reportID;
    pCmdData = command.dataBuf;
    len = command.dataLength;

    enabled = OSDisableInterrupts();

    devHandle = p->devHandle;
    status = p->status;

    if (devHandle < 0) {
        OSRestoreInterrupts(enabled);
        return WPAD_ERR_INVALID;
    }

    p->status = WPAD_ERR_COMMUNICATION_ERROR;
    rumble = p->motorRunning & _wpadRumbleFlag;

    if (reportID == RPTID_SET_RUMBLE) {
        p->status = status;
    } else if (reportID == RPTID_SEND_SPEAKER_DATA) {
        p->status = status;
        p->audioFrames--;
    } else {
        switch (reportID) {
        case RPTID_WRITE_DATA:
            break;

        case RPTID_READ_DATA:
            p->wmReadHadError = 0;
            p->wmReadAddress = command.readAddress;
            p->wmReadLength = command.readLength;
            p->wmReadDataPtr = command.dstBuf;
            break;

        case RPTID_REQUEST_STATUS:
            p->status = status;
            p->wpInfoOut = command.statusReportOut;
            p->statusReqBusy = TRUE;
            break;

        default:
            pCmdData[0] |= (1 << RPT_OUT_FLAG_REQUEST_ACK_RPT);
            break;
        }

        p->cmdBlkCB = command.cmdCB;
        p->lastReportID = reportID;
        p->lastReportSendTime = __OSGetSystemTime() + OS_SEC_TO_TICKS(2);
        p->UNK_0xB08 = 0;
    }

    OSRestoreInterrupts(enabled);

    pBuffer = GKI_getbuf((u8)(len + 18));
    pBuffer->len = (u8)(len + 1);
    pBuffer->offset = 10;

    pRptData = &((u8*)(pBuffer + 1))[pBuffer->offset];
    pRptData[0] = reportID;
    memcpy(&pRptData[1], pCmdData, len);

    if (rumble) {
        pRptData[RPT_OUT_FLAGS] |= (1 << RPT_OUT_FLAG_RUMBLE);
    } else {
        pRptData[RPT_OUT_FLAGS] &= ~(1 << RPT_OUT_FLAG_RUMBLE);
    }

    BTA_HhSendData(devHandle, pBuffer);

    return WPAD_ERR_OK;
}

static void __wpadCalcRadioQuality(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u16 a;

    if (_wpadSenseCnt != 10) {
        return;
    }

    a = p->radioSensitivity * 9;
    a += (u16)(p->copyOutCount * 100 / 2u);
    a /= 10;
    a = MIN(100, a);

    p->radioSensitivity = a;
    p->copyOutCount = 0;

    if (p->radioQuality != WPAD_RADIO_QUALITY_GOOD) {
        if (a > 85) {
            p->radioQuality = WPAD_RADIO_QUALITY_GOOD;
            p->radioQualityOkMs = 0;
        } else if (a > 80) {
            p->radioQualityOkMs++;

            if (p->radioQualityOkMs >= 20) {
                p->radioQuality = WPAD_RADIO_QUALITY_GOOD;
                p->radioQualityOkMs = 0;
            }
        }
    } else if (a < 75) {
        p->radioQuality = WPAD_RADIO_QUALITY_BAD;
        p->radioQualityOkMs = 0;
    } else if (a < 80) {
        p->radioQualityOkMs++;

        if (p->radioQualityOkMs >= 1) {
            p->radioQuality = WPAD_RADIO_QUALITY_BAD;
            p->radioQualityOkMs = 0;
        }
    }
}

// Size of the status of a data format
static u32 __wpadFmt2Size(u32 format) {
    u32 size;

    switch (format) {
    case WPAD_FMT_FS_BTN:
    case WPAD_FMT_FS_BTN_ACC:
    case WPAD_FMT_FS_BTN_ACC_DPD:
        size = sizeof(WPADFSStatus);
        break;

    case WPAD_FMT_CLASSIC_BTN:
    case WPAD_FMT_CLASSIC_BTN_ACC:
    case WPAD_FMT_CLASSIC_BTN_ACC_DPD:
    case WPAD_FMT_GUITAR:
    case WPAD_FMT_DRUM:
    case WPAD_FMT_TAIKO:
    case WPAD_FMT_TURNTABLE:
        size = sizeof(WPADCLStatus);
        break;

    case WPAD_FMT_BULK:
        size = sizeof(WPADBKStatus);
        break;

    case WPAD_FMT_TRAIN:
        size = sizeof(WPADTRStatus);
        break;

    case WPAD_FMT_20:
        size = sizeof(WPADFSStatus);
        break;

    case WPAD_FMT_BALANCE_CHECKER:
        size = sizeof(WPADBLStatus);
        break;

    case WPAD_FMT_VSM:
        size = sizeof(WPADVSStatus);
        break;

    case WPAD_FMT_BTN_ACC_DPD_EXTENDED:
        size = sizeof(WPADStatusEx);
        break;

    case WPAD_FMT_MOTION_PLUS:
        size = sizeof(WPADMPStatus);
        break;

    default:
        size = sizeof(WPADStatus);
        break;
    }

    return size;
}

static u8 IsButtonChanged(u16 lhs, u16 rhs) {
    return lhs != rhs ? TRUE : FALSE;
}

static u8 IsAnalogChanged(s32 lhs, s32 rhs, s32 threshold) {
    s32 diff = lhs - rhs < 0 ? rhs - lhs : lhs - rhs;
    return diff > threshold ? TRUE : FALSE;
}

static BOOL CalcAccNoise(WPADCB* p, BOOL changed) {
    if (changed) {
        p->filterDiffAcc++;

        if (p->filterDiffAcc > _wpad_diff_count_threshold[0]) {
            p->filterDiffAcc = 0;
            p->filterSameAcc = 0;
            return TRUE;
        }
    } else {
        p->filterSameAcc =
            (p->filterSameAcc + 1) % _wpad_hyst_count_threshold[0];

        if (p->filterSameAcc == _wpad_hyst_count_threshold[0] - 1 &&
            p->filterDiffAcc > 0) {
            p->filterDiffAcc--;
        }
    }

    return FALSE;
}

static BOOL CalcDpdNoise(WPADCB* p, BOOL changed) {
    if (changed) {
        p->filterDiffDpd++;

        if (p->filterDiffDpd > _wpad_diff_count_threshold[1]) {
            p->filterDiffDpd = 0;
            p->filterSameDpd = 0;
            return TRUE;
        }
    } else {
        p->filterSameDpd =
            (p->filterSameDpd + 1) % _wpad_hyst_count_threshold[1];

        if (p->filterSameDpd == _wpad_hyst_count_threshold[1] - 1 &&
            p->filterDiffDpd > 0) {
            p->filterDiffDpd--;
        }
    }

    return FALSE;
}

static BOOL CalcExtNoise(WPADCB* p, BOOL changed) {
    if (changed) {
        p->filterDiffExt++;

        if (p->filterDiffExt > _wpad_diff_count_threshold[2]) {
            p->filterDiffExt = 0;
            p->filterSameExt = 0;
            return TRUE;
        }
    } else {
        p->filterSameExt =
            (p->filterSameExt + 1) % _wpad_hyst_count_threshold[2];

        if (p->filterSameExt == _wpad_hyst_count_threshold[2] - 1 &&
            p->filterDiffExt > 0) {
            p->filterDiffExt--;
        }
    }

    return FALSE;
}

static BOOL CalcMpNoise(WPADCB* p, BOOL changed) {
    if (changed) {
        p->filterDiffMp++;

        if (p->filterDiffMp > _wpad_diff_count_threshold[3]) {
            p->filterDiffMp = 0;
            p->filterSameMp = 0;
            return TRUE;
        }
    } else {
        p->filterSameMp =
            (p->filterSameMp + 1) % _wpad_hyst_count_threshold[3];

        if (p->filterSameMp == _wpad_hyst_count_threshold[3] - 1 &&
            p->filterDiffMp > 0) {
            p->filterDiffMp--;
        }
    }

    return FALSE;
}

static BOOL __wpadIsControllerDataChanged(WPADCB* p, WPADStatus* pLhs,
                                          WPADStatus* pRhs) {
    u8 changed = FALSE;

    if ((pLhs->err == WPAD_ERR_OK || pLhs->err == WPAD_ERR_CORRUPTED) &&
        (pRhs->err == WPAD_ERR_OK || pRhs->err == WPAD_ERR_CORRUPTED)) {

        changed |= IsButtonChanged(pLhs->button, pRhs->button);

        changed |=
            CalcAccNoise(p, IsAnalogChanged(pLhs->accX, pRhs->accX, 12) |
                                IsAnalogChanged(pLhs->accY, pRhs->accY, 12) |
                                IsAnalogChanged(pLhs->accZ, pRhs->accZ, 12));

        changed |= CalcDpdNoise(
            p, IsAnalogChanged(pLhs->obj[0].x, pRhs->obj[0].x, 2) |
                   IsAnalogChanged(pLhs->obj[0].y, pRhs->obj[0].y, 2) |
                   IsAnalogChanged(pLhs->obj[1].x, pRhs->obj[1].x, 2) |
                   IsAnalogChanged(pLhs->obj[1].y, pRhs->obj[1].y, 2) |
                   IsAnalogChanged(pLhs->obj[2].x, pRhs->obj[2].x, 2) |
                   IsAnalogChanged(pLhs->obj[2].y, pRhs->obj[2].y, 2) |
                   IsAnalogChanged(pLhs->obj[3].x, pRhs->obj[3].x, 2) |
                   IsAnalogChanged(pLhs->obj[3].y, pRhs->obj[3].y, 2));
    }

    if (pLhs->err == WPAD_ERR_OK && pRhs->err == WPAD_ERR_OK) {
        switch (p->dataFormat) {
        case WPAD_FMT_FS_BTN:
        case WPAD_FMT_FS_BTN_ACC:
        case WPAD_FMT_FS_BTN_ACC_DPD: {
            WPADFSStatus* pLhsFS = (WPADFSStatus*)pLhs;
            WPADFSStatus* pRhsFS = (WPADFSStatus*)pRhs;

            changed |= CalcExtNoise(
                p, IsAnalogChanged(pLhsFS->fsAccX, pRhsFS->fsAccX, 12) |
                       IsAnalogChanged(pLhsFS->fsAccY, pRhsFS->fsAccY, 12) |
                       IsAnalogChanged(pLhsFS->fsAccZ, pRhsFS->fsAccZ, 12));

            changed |= IsAnalogChanged(pLhsFS->fsStickX, pRhsFS->fsStickX, 1);
            changed |= IsAnalogChanged(pLhsFS->fsStickY, pRhsFS->fsStickY, 1);
            break;
        }

        case WPAD_FMT_CLASSIC_BTN:
        case WPAD_FMT_CLASSIC_BTN_ACC:
        case WPAD_FMT_CLASSIC_BTN_ACC_DPD:
        case WPAD_FMT_GUITAR:
        case WPAD_FMT_DRUM:
        case WPAD_FMT_TAIKO:
        case WPAD_FMT_TURNTABLE: {
            WPADCLStatus* pLhsCL = (WPADCLStatus*)pLhs;
            WPADCLStatus* pRhsCL = (WPADCLStatus*)pRhs;
            s32 leftStickDiv;
            s32 rightStickDiv;
            s32 triggerDiv;

            switch (p->devMode) {
            case WPAD_DEV_MODE_CLASSIC_REDUCED:
                leftStickDiv = 16;
                rightStickDiv = 32;
                triggerDiv = 8;
                break;

            case WPAD_DEV_MODE_CLASSIC_STANDARD:
                leftStickDiv = 4;
                rightStickDiv = 4;
                triggerDiv = 1;
                break;

            default:
                leftStickDiv = 1;
                rightStickDiv = 1;
                triggerDiv = 1;
                break;
            }

            changed |= IsButtonChanged(pLhsCL->clButton, pRhsCL->clButton);

            changed |= IsAnalogChanged(pLhsCL->clLStickX / leftStickDiv,
                                       pRhsCL->clLStickX / leftStickDiv, 1);
            changed |= IsAnalogChanged(pLhsCL->clLStickY / leftStickDiv,
                                       pRhsCL->clLStickY / leftStickDiv, 1);

            changed |= IsAnalogChanged(pLhsCL->clRStickX / rightStickDiv,
                                       pRhsCL->clRStickX / rightStickDiv, 1);
            changed |= IsAnalogChanged(pLhsCL->clRStickY / rightStickDiv,
                                       pRhsCL->clRStickY / rightStickDiv, 1);

            changed |= IsAnalogChanged(pLhsCL->clTriggerL / triggerDiv,
                                       pRhsCL->clTriggerL / triggerDiv, 1);
            changed |= IsAnalogChanged(pLhsCL->clTriggerR / triggerDiv,
                                       pRhsCL->clTriggerR / triggerDiv, 1);
            break;
        }

        case WPAD_FMT_TRAIN: {
            WPADTRStatus* pLhsTR = (WPADTRStatus*)pLhs;
            WPADTRStatus* pRhsTR = (WPADTRStatus*)pRhs;

            changed |= IsButtonChanged(pLhsTR->trButton, pRhsTR->trButton);
            changed |= IsAnalogChanged(pLhsTR->brake, pRhsTR->brake, 1);
            changed |= IsAnalogChanged(pLhsTR->mascon, pRhsTR->mascon, 1);
            break;
        }

        case WPAD_FMT_20: {
            WPAD29Status* pLhs29 = (WPAD29Status*)pLhs;
            WPAD29Status* pRhs29 = (WPAD29Status*)pRhs;

            changed |= IsAnalogChanged(pLhs29->at_0x2a, pRhs29->at_0x2a, 1);
            changed |= IsAnalogChanged(pLhs29->at_0x2c, pRhs29->at_0x2c, 1);
            changed |= IsAnalogChanged(pLhs29->at_0x2e, pRhs29->at_0x2e, 2);
            break;
        }

        case WPAD_FMT_BALANCE_CHECKER: {
            WPADBLStatus* pLhsBL = (WPADBLStatus*)pLhs;
            WPADBLStatus* pRhsBL = (WPADBLStatus*)pRhs;

            changed |= CalcExtNoise(
                p, IsAnalogChanged(pLhsBL->press[0], pRhsBL->press[0], 50) |
                       IsAnalogChanged(pLhsBL->press[1], pRhsBL->press[1], 50) |
                       IsAnalogChanged(pLhsBL->press[2], pRhsBL->press[2], 50) |
                       IsAnalogChanged(pLhsBL->press[3], pRhsBL->press[3], 50));
            break;
        }

        case WPAD_FMT_VSM: {
            WPADVSStatus* pLhsVS = (WPADVSStatus*)pLhs;

            if (p->vsFirmware != 0) {
                changed |= pLhsVS->at_0x42 > 200 ? TRUE : FALSE;
            }
            break;
        }

        case WPAD_FMT_MOTION_PLUS: {
            WPADMPStatus* pLhsMP = (WPADMPStatus*)pLhs;
            WPADMPStatus* pRhsMP = (WPADMPStatus*)pRhs;

            changed |=
                CalcMpNoise(p, IsAnalogChanged(pLhsMP->pitch, pRhsMP->pitch, 64) |
                                   IsAnalogChanged(pLhsMP->yaw, pRhsMP->yaw, 64) |
                                   IsAnalogChanged(pLhsMP->roll, pRhsMP->roll, 64));

            if ((pLhsMP->stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED) &&
                (pRhsMP->stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {

                if (p->devMode == WPAD_DEV_MODE_MPLS_PT_FS) {
                    changed |= CalcExtNoise(
                        p, IsAnalogChanged(pLhsMP->ext.fs.fsAccX,
                                           pRhsMP->ext.fs.fsAccX, 12) |
                               IsAnalogChanged(pLhsMP->ext.fs.fsAccY,
                                               pRhsMP->ext.fs.fsAccY, 12) |
                               IsAnalogChanged(pLhsMP->ext.fs.fsAccZ,
                                               pRhsMP->ext.fs.fsAccZ, 12));

                    changed |= IsAnalogChanged(pLhsMP->ext.fs.fsStickX,
                                               pRhsMP->ext.fs.fsStickX, 1);
                    changed |= IsAnalogChanged(pLhsMP->ext.fs.fsStickY,
                                               pRhsMP->ext.fs.fsStickY, 1);
                } else if (p->devMode == WPAD_DEV_MODE_MPLS_PT_CLASSIC) {
                    changed |= IsButtonChanged(pLhsMP->ext.cl.clButton,
                                               pRhsMP->ext.cl.clButton);

                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clLStickX / 16,
                                               pRhsMP->ext.cl.clLStickX / 16, 1);
                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clLStickY / 16,
                                               pRhsMP->ext.cl.clLStickY / 16, 1);

                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clRStickX / 32,
                                               pRhsMP->ext.cl.clRStickX / 32, 1);
                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clRStickY / 32,
                                               pRhsMP->ext.cl.clRStickY / 32, 1);

                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clTriggerL / 8,
                                               pRhsMP->ext.cl.clTriggerL / 8, 1);
                    changed |= IsAnalogChanged(pLhsMP->ext.cl.clTriggerR / 8,
                                               pRhsMP->ext.cl.clTriggerR / 8, 1);
                }
            }
            break;
        }
        }
    }

    return changed;
}

void WPADRecalibrate(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    p->calibrated = FALSE;
    p->comboHeld = 0;

    OSRestoreInterrupts(enabled);
}

static void __wpadCalcRecalibration(s32 chan, WPADStatus* pStatus) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8 pressed = 0;
    u16 clButton = 0;

    if (pStatus->err != WPAD_ERR_OK && pStatus->err != WPAD_ERR_CORRUPTED) {
        return;
    }

    if (pStatus->button == (WPAD_BUTTON_A | WPAD_BUTTON_B | WPAD_BUTTON_PLUS |
                            WPAD_BUTTON_MINUS) &&
        (p->dataFormat == WPAD_FMT_FS_BTN ||
         p->dataFormat == WPAD_FMT_FS_BTN_ACC ||
         p->dataFormat == WPAD_FMT_FS_BTN_ACC_DPD ||
         p->dataFormat == WPAD_FMT_CLASSIC_BTN ||
         p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC ||
         p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC_DPD ||
         p->dataFormat == WPAD_FMT_MOTION_PLUS)) {
        pressed = 1;
    }

    if (p->devType == WPAD_DEV_CLASSIC) {
        clButton = ((WPADCLStatus*)pStatus)->clButton;
    }

    if (p->devType == WPAD_DEV_MPLS_PT_CLASSIC) {
        clButton = ((WPADMPStatus*)pStatus)->ext.cl.clButton;
    }

    if (clButton == (WPAD_BUTTON_CL_A | WPAD_BUTTON_CL_B | WPAD_BUTTON_CL_PLUS |
                     WPAD_BUTTON_CL_MINUS) &&
        (p->dataFormat == WPAD_FMT_CLASSIC_BTN ||
         p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC ||
         p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC_DPD ||
         p->dataFormat == WPAD_FMT_MOTION_PLUS)) {
        pressed = 1;
    }

    p->comboHeld += pressed;

    if (p->comboHeld > 600) {
        WPADRecalibrate(chan);
    }
}

static void __wpadCalcControllerData(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL active = FALSE;
    BOOL enabled;
    u8 rxBufIndex;
    WPADStatus* pStatus;
    BOOL changed;

    if (_wpadCheckCnt != 5) {
        return;
    }

    enabled = OSDisableInterrupts();

    rxBufIndex = p->rxBufIndex == 0 ? 1 : 0;
    pStatus = (WPADStatus*)p->rxBufs[rxBufIndex];

    OSRestoreInterrupts(enabled);

    changed =
        __wpadIsControllerDataChanged(p, pStatus, (WPADStatus*)p->rxBufMain);
    __wpadCalcRecalibration(chan, pStatus);

    if (changed) {
        active = TRUE;
        p->lastControllerDataUpdate = __OSGetSystemTime();
        memcpy(p->rxBufMain, pStatus, RX_BUFFER_SIZE);
    } else if (_wpadSleepTime != 0) {
        s32 time =
            OS_TICKS_TO_SEC(__OSGetSystemTime() - p->lastControllerDataUpdate);

        if (time > _wpadSleepTime * 60) {
            WPADiDisconnect(chan);
        }
    }

    if (((WPADStatus*)p->rxBufMain)->err != WPAD_ERR_OK &&
        ((WPADStatus*)p->rxBufMain)->err != WPAD_ERR_CORRUPTED) {
        memcpy(p->rxBufMain, pStatus, RX_BUFFER_SIZE);
    }

    if (active) {
        __VIResetRFIdle();
    }
}

static s32 WPADiSendData(s32 chan, WPADCommand command) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    s32 status;

    enabled = OSDisableInterrupts();

    if (p->statusReqBusy) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
    } else {
        status = WPADiGetStatus(chan);
    }

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_OK) {
        status = __wpadSendDataSub(chan, command);
    } else if (status == WPAD_ERR_COMMUNICATION_ERROR) {
        if (OS_TICKS_TO_SEC(__OSGetSystemTime() - p->lastReportSendTime) > 1) {
            p->lastReportSendTime = __OSGetSystemTime();
            WPADiDisconnect(chan);
        }
    }

    return status;
}

static BOOL __wpadReconnect(void) {
    s32 onReconnect = _wpadOnReconnect;

    if (onReconnect >= 0) {
        if (--_wpadReconnectWait <= 0) {
            BTA_DmSendHciReset();
            OSCancelAlarm(&_wpadManageAlarm);
            WUDSetHidRecvCallback(NULL);
            WUDShutdown(onReconnect);
        }

        return TRUE;
    }

    return FALSE;
}

static void __wpadCheckAfh(void) {
    u8* pWifiChannel;
    BOOL enabled;

    if (_wpadAfhCnt != 60000) {
        return;
    }

    pWifiChannel = OSPhysicalToCached(OS_PHYS_WIFI_AFH_CHANNEL);
    DCInvalidateRange(pWifiChannel, sizeof(*pWifiChannel));

    if (_wpadAfhChannel != *pWifiChannel) {
        enabled = OSDisableInterrupts();
        _wpadAfhChannel = *pWifiChannel;
        OSRestoreInterrupts(enabled);

        WUDSetDisableChannel(_wpadAfhChannel);
    }
}

static u8 __GetDpdSensitivity(void) {
    u8 sense = SCGetBtDpdSensibility();

    if (sense < WPAD_MIN_DPD_SENS) {
        sense = WPAD_MIN_DPD_SENS;
    }

    if (sense > WPAD_MAX_DPD_SENS) {
        sense = WPAD_MAX_DPD_SENS;
    }

    return sense;
}

static u8 __GetSensorBarPosition(void) {
    u8 pos = SCGetWpadSensorBarPosition();
    return pos == SC_SENSOR_BAR_TOP ? WPAD_SENSOR_BAR_TOP : WPAD_SENSOR_BAR_BOTTOM;
}

static u32 __GetMotorMode(void) {
    u8 mode = SCGetWpadMotorMode();
    return mode == SC_MOTOR_ON ? WPAD_MOTOR_ON : WPAD_MOTOR_OFF;
}

static u8 __ClampSpeakerVolume(u8 volume) {
    u8 result = volume;

    if (volume <= 0) {
        result = 0;
    }

    if (volume >= WPAD_MAX_SPEAKER_VOLUME) {
        result = WPAD_MAX_SPEAKER_VOLUME;
    }

    return result;
}

static u8 __GetSpeakerVolume(void) {
    u8 volume = SCGetWpadSpeakerVolume();
    return __ClampSpeakerVolume(volume);
}

static void __wpadGetScSettings(void) {
    if (SCCheckStatus() != SC_STATUS_OK) {
        return;
    }

    WUDUpdateSCSetting();

    if (!_wpadSCSetting) {
        return;
    }

    _wpadDpdSense = __GetDpdSensitivity();
    _wpadSensorBarPos = __GetSensorBarPosition();
    _wpadRumbleFlag = __GetMotorMode();
    _wpadSpeakerVol = __GetSpeakerVolume();

    _wpadSCSetting = FALSE;
}

static BOOL __wpadProcessExtCommand(s32 chan) {
    BOOL success = FALSE;
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADCommand command;

    if (_wpadExtCnt[chan] == 5) {
        if (WPADiGetCommand(&p->extCmdQueue, &command)) {
            if (command.reportID == RPTID_SET_DATA_REPORT_MODE ||
                p->wpInfo.attach) {

                if (WPADiSendData(chan, command) == WPAD_ERR_OK) {
                    WPADiPopCommand(&p->extCmdQueue);
                    success = TRUE;
                    _wpadExtCnt[chan] = 0;
                }
            }
        }
    }

    return success;
}

static BOOL __wpadProcessCommand(s32 chan, BOOL success) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADCommand command;

    if (success) {
        return TRUE;
    }

    if (WPADiGetCommand(&p->stdCmdQueue, &command)) {
        if (WPADiSendData(chan, command) == WPAD_ERR_OK) {
            WPADiPopCommand(&p->stdCmdQueue);
            return TRUE;
        }
    }

    return FALSE;
}

static void __wpadProcessMotor(s32 chan, BOOL success) {
    WPADCommand command;

    if (success == TRUE ||
        __GetCmdNumber(&__rvl_p_wpadcb[chan]->stdCmdQueue) > 0) {
        __rvl_p_wpadcb[chan]->motorBusy = FALSE;
    } else if (_wpadRumbleCnt[chan] == 5) {
        __rvl_p_wpadcb[chan]->motorBusy = FALSE;

        command.reportID = RPTID_SET_RUMBLE;
        command.dataLength = RPT10_SIZE;
        command.dataBuf[RPT10_RUMBLE] = 0;
        command.cmdCB = NULL;
        __wpadSendDataSub(chan, command);
    }
}

static void __wpadManageHandler(void) {
    WPADLibStatus status;
    WPADChannel chan;
    BOOL success;

    status = WPADGetStatus();

    if (status != WPAD_LIB_STATUS_3) {
        if (status == WPAD_LIB_STATUS_2 && !_wpadInitialized) {
            _wpadInitialized = TRUE;
            _wpadReconnectWait = RECONNECT_WAIT;
            WUDSetHidConnCallback(__wpadConnectionCallback);
            WUDSetHidRecvCallback(__wpadReceiveCallback);
        }
        return;
    }

    if (__wpadReconnect()) {
        return;
    }

    __wpadCheckAfh();
    __wpadGetScSettings();

    for (chan = WPAD_CHAN0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        if (__rvl_p_wpadcb[chan]->used) {
            success = __wpadProcessExtCommand(chan);
            _wpadExtCnt[chan] =
                _wpadExtCnt[chan] == 5 ? _wpadExtCnt[chan] : _wpadExtCnt[chan] + 1;

            success |= __wpadProcessCommand(chan, success);
            __wpadProcessMotor(chan, success);
            _wpadRumbleCnt[chan] =
                __rvl_p_wpadcb[chan]->motorBusy ? _wpadRumbleCnt[chan] + 1 : 0;

            __wpadCalcControllerData(chan);
            __wpadCalcRadioQuality(chan);
        }

        if (__rvl_p_wpadcb[chan]->extWasDetached) {
            if (__rvl_p_wpadcb[chan]->extDetachedWait-- < 0) {
                __rvl_p_wpadcb[chan]->extWasDetached = FALSE;
            }
        }

        __wpadCertWork(chan);

        if (IS_MOTION_PLUS(__rvl_p_wpadcb[chan]->devType)) {
            if (__rvl_p_wpadcb[chan]->mplsUptimeMs < 200) {
                __rvl_p_wpadcb[chan]->mplsUptimeMs++;
            }
        }
    }

    _wpadSenseCnt = _wpadSenseCnt == 10 ? 0 : _wpadSenseCnt + 1;
    _wpadCheckCnt = _wpadCheckCnt == 5 ? 0 : _wpadCheckCnt + 1;
    _wpadAfhCnt = _wpadAfhCnt == 60000 ? 0 : _wpadAfhCnt + 1;

    BTA_HhGetAclQueueInfo();
}

static void __wpadManageHandler0(OSAlarm* pAlarm, OSContext* pContext) {
    OSSwitchFiberEx((u32)pAlarm, (u32)pContext, 0, 0, __wpadManageHandler,
                    __wpadManageHandlerStack +
                        sizeof(__wpadManageHandlerStack));
}

static void __wpadClearControlBlock(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->wpInfoOut = NULL;
    p->motorRunning = FALSE;
    p->cmdBlkCB = NULL;
    p->extensionCB = NULL;
    p->samplingCB = NULL;
    p->samplingBuf = NULL;
    p->samplingBufIndex = 0;
    p->samplingBufSize = 0;
    p->dataFormat = WPAD_FMT_CORE_BTN;
    p->status = WPAD_ERR_NO_CONTROLLER;
    p->devType = WPAD_DEV_NOT_FOUND;
    p->devMode = WPAD_DEV_MODE_NORMAL;
    p->calibrated = FALSE;
    p->comboHeld = 0;
    p->statusReqBusy = FALSE;
    p->defaultDpdSize = 12;
    p->currentDpdCommand = WPAD_DPD_DISABLE;
    p->pendingDpdCommand = WPAD_DPD_DISABLE;
    p->filterDiffAcc = 0;
    p->filterSameAcc = 0;
    p->filterDiffDpd = 0;
    p->filterSameDpd = 0;
    p->filterDiffExt = 0;
    p->filterSameExt = 0;
    p->filterDiffMp = 0;
    p->filterSameMp = 0;
    p->lastControllerDataUpdate = __OSGetSystemTime();
    p->lastReportSendTime = __OSGetSystemTime();
    p->UNK_0xB08 = 0;
    p->UNK_0x90D = 0;
    p->UNK_0x908 = 0;
    p->wmReadDataPtr = NULL;
    p->wmReadAddress = 0;
    p->wmReadLength = 0;
    p->wmReadHadError = 0;
    p->devHandle = WUD_DEV_HANDLE_INVALID;
    p->used = FALSE;
    p->handshakeFinished = FALSE;
    p->configIndex = 0;
    p->radioQuality = WPAD_RADIO_QUALITY_BAD;
    p->radioQualityOkMs = 0;
    p->audioFrames = 0;
    p->UNK_0xB7A = 0;
    p->radioSensitivity = 0;
    p->copyOutCount = 0;
    p->sleeping = TRUE;
    p->getInfoBusy = FALSE;
    p->getInfoCB = NULL;
    p->contReport = FALSE;
    p->blcBattery = 4;
    p->savedDevType = WPAD_DEV_NOT_FOUND;
    p->extWasDetached = FALSE;
    p->extDetachedWait = 0;
    p->interleaveFlags = WPAD_ILBUF_NONE;

    memset(&p->wpInfo, 0, sizeof(p->wpInfo));
    memset(p->wmReadDataBuf, 0, sizeof(p->wmReadDataBuf));
    memset(&p->devConfig, 0, sizeof(p->devConfig));
    memset(&p->extConfig, 0, sizeof(p->extConfig));
    memset(p->encryptionKey, 0, sizeof(p->encryptionKey));
    memset(p->decryptAddTable, 0, sizeof(p->decryptAddTable));
    memset(p->decryptXorTable, 0, sizeof(p->decryptXorTable));
    memset(&p->gameInfo, 0, sizeof(p->gameInfo));

    p->rxBufIndex = 0;
    memset(p->rxBufs, 0, sizeof(p->rxBufs));
    ((WPADStatus*)p->rxBufs[0])->err = WPAD_ERR_NO_CONTROLLER;
    ((WPADStatus*)p->rxBufs[1])->err = WPAD_ERR_NO_CONTROLLER;
    memcpy(p->rxBufMain, p->rxBufs[0], RX_BUFFER_SIZE);

    p->gameInfoErr[0] = -1;
    p->gameInfoErr[1] = -1;

    p->stdCmdQueue.buffer = p->stdCmdQueueList;
    p->stdCmdQueue.capacity = ARRAY_SIZE(p->stdCmdQueueList);
    p->extCmdQueue.buffer = p->extCmdQueueList;
    p->extCmdQueue.capacity = ARRAY_SIZE(p->extCmdQueueList);
    WPADiClearQueue(&p->stdCmdQueue);
    WPADiClearQueue(&p->extCmdQueue);

    p->UNK_0x93A = 0;
    p->mpModeBusy = FALSE;
    p->mpModeReadBuf[0] = 0;
    p->mpModeReadBuf[1] = 0;
    p->mpModeRequest = 0;
    p->mpModeRetryCount = 3;
    p->noParseMplsCount = 5;
    p->mpModeCB = NULL;
    p->mplsUptimeMs = 0;

    p->certChallenge = -1;
    p->certBusy = FALSE;
    p->certStage = -1;
    p->certResult = 0;
    p->certWait = 3000;
    p->certRetryCount = 2;
    p->certParamOffset = 0;
    p->certParamPtr = NULL;
    memset(p->certParamX, 0, sizeof(p->certParamX));
    memset(p->certParamY, 0, sizeof(p->certParamY));
    memset(p->certWork, 0, sizeof(p->certWork));
    p->certWork[0] = 1;
    p->certParamY[0] = 1;
    p->certParamX[0] = 1;

    p->extErrCount = 0;
    p->lastExtErr = -1;
    p->lastExtDevType = WPAD_DEV_NOT_FOUND;
    p->lastExtSize = 0;
    memset(p->lastExtData, 0, sizeof(p->lastExtData));

    WPADiClearMemBlock(chan);

    p->UNK_0xAE4 = 0;
    _wpadExtCnt[chan] = 0;
    _wpadRumbleCnt[chan] = 0;
    p->UNK_0xBBE = -1;
}

static void __wpadInitSub(void) {
    BOOL enabled;
    s32 chan;
    int i;

    enabled = OSDisableInterrupts();
    ACRWriteReg(ACR_GPIO1BOUT, ACRReadReg(ACR_GPIO1BOUT) | GPIO_SENSORBAR);
    OSRestoreInterrupts(enabled);

    for (i = 0; i < WUD_MAX_DEV_ENTRY; i++) {
        _wpadHandle2PortTable[i] = WUD_DEV_HANDLE_INVALID;
    }

    for (chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        __rvl_p_wpadcb[chan] = &__rvl_wpadcb[chan];
        _wpadIsUsedChannel[chan] = FALSE;

        __rvl_wpadcb[chan].connectCB = NULL;
        __wpadClearControlBlock(chan);
        OSInitThreadQueue(&__rvl_wpadcb[chan].threadQueue);
        __rvl_p_wpadcb[chan]->certPassed = FALSE;

        _wpadExtCnt[chan] = 0;
        _wpadRumbleCnt[chan] = 0;
    }

    _wpadSleepTime = 5;
    _wpadGameCode = OSGetAppGamename();
    _wpadGameType = OSGetAppType();
    _wpadDpdSense = __GetDpdSensitivity();
    _wpadSensorBarPos = __GetSensorBarPosition();
    _wpadRumbleFlag = __GetMotorMode();
    _wpadSpeakerVol = __GetSpeakerVolume();
    _wpadSenseCnt = 0;
    _wpadCheckCnt = 0;
    _wpadAfhCnt = 0;
    _wpadShutdownFlag = FALSE;
    _wpadSCSetting = TRUE;
    _wpadAfhChannel = -1;
    _wpadUsedCallback = FALSE;

    OSRegisterVersion(__WPADVersion);

    if (_wpadVSMInit != NULL) {
        _wpadVSMInit();
    }

    if (_wpadTRNInit != NULL) {
        _wpadTRNInit();
    }

    if (_wpadGTRInit != NULL) {
        _wpadGTRInit();
    }

    if (_wpadDRMInit != NULL) {
        _wpadDRMInit();
    }

    if (_wpadTKOInit != NULL) {
        _wpadTKOInit();
    }

    if (_wpadTBLInit != NULL) {
        _wpadTBLInit();
    }

    if (_wpadBLKInit != NULL) {
        _wpadBLKInit();
    }

    if (_wpadWBCInit != NULL) {
        _wpadWBCInit();
    }

    OSCreateAlarm(&_wpadManageAlarm);
    OSSetPeriodicAlarm(&_wpadManageAlarm, OSGetTime(), OS_MSEC_TO_TICKS(1),
                       __wpadManageHandler0);
}

void WPADInit(void) {
    _wpadStartup = TRUE;

    if (!_wpadRegisterShutdownFunc) {
        OSRegisterShutdownFunction(&ShutdownFunctionInfo);
        _wpadRegisterShutdownFunc = TRUE;
    }

    if (WUDInit()) {
        _wpadInitialized = FALSE;
        _wpadOnReconnect = -1;
        _wpadReconnectWait = RECONNECT_WAIT;
        __wpadInitSub();
    }
}

BOOL WPADStartFastSimpleSync(void) {
    return WUDStartFastSyncSimple();
}

BOOL WPADStopSimpleSync(void) {
    return WUDStopSyncSimple();
}

WPADSyncDeviceCallback
WPADSetSimpleSyncCallback(WPADSyncDeviceCallback pCallback) {
    return WUDSetSyncSimpleCallback(pCallback);
}

void WPADRegisterAllocator(WPADAllocFunc pAllocFunc, WPADFreeFunc pFreeFunc) {
    WUDRegisterAllocator(pAllocFunc, pFreeFunc);
}

WPADLibStatus WPADGetStatus(void) {
    return (WPADLibStatus)WUDGetStatus();
}

u8 WPADGetRadioSensitivity(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8 sensitivity;
    BOOL enabled = OSDisableInterrupts();

    sensitivity = p->radioSensitivity;

    OSRestoreInterrupts(enabled);

    return sensitivity;
}

u8 WPADGetSensorBarPosition(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 pos = _wpadSensorBarPos;
    OSRestoreInterrupts(enabled);
    return pos;
}

static s32 WPADiGetStatus(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = p->status;

    OSRestoreInterrupts(enabled);
    return status;
}

static s8 __wpadGetDevHandle(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s8 devHandle = p->devHandle;

    OSRestoreInterrupts(enabled);
    return devHandle;
}

void WPADGetAddress(s32 chan, BD_ADDR_PTR pAddr) {
    s8 devHandle = __wpadGetDevHandle(chan);
    BD_ADDR_PTR pDevAddr = _WUDGetDevAddr(devHandle);

    if (pDevAddr != NULL) {
        memcpy(pAddr, pDevAddr, BD_ADDR_LEN);
    } else {
        memset(pAddr, 0, BD_ADDR_LEN);
    }
}

static void WPADiDisconnect(s32 chan) {
    BD_ADDR addr;

    if (WPADiGetStatus(chan) != WPAD_ERR_NO_CONTROLLER) {
        WPADGetAddress(chan, addr);
        btm_remove_acl(addr);
    }
}

static void __wpadSetupConnectionCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (status == WPAD_ERR_OK) {
        p->handshakeFinished = TRUE;

        if (p->connectCB != NULL) {
            p->connectCB(chan, status);
        }
    } else {
        WPADiDisconnect(chan);
    }
}

static void __wpadAbortConnectionCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (status != WPAD_ERR_OK) {
        WPADiClearQueue(&p->stdCmdQueue);
        WPADiDisconnect(chan);
    }
}

// Checks the data that the setup reads at 0xA600F0
// The name is descriptive.
static void __wpadMotionPlusCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (status == WPAD_ERR_OK && p->wmReadDataBuf[15] == 5) {
        p->UNK_0xBBE = p->wmReadDataBuf[10];
    } else if (status == WPAD_ERR_TRANSFER) {
        p->UNK_0xBBE = 0;
    }

    if (p->UNK_0xBBE != 0 && p->UNK_0xBBE != 1) {
        WPADiClearQueue(&p->stdCmdQueue);
        WPADiDisconnect(chan);
    }
}

static void __wpadInitConnectionCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    u32 address;
    u16 size;
    u8 port;

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return;
    }

    enabled = OSDisableInterrupts();
    p->configIndex = status == WPAD_ERR_OK ? 1 : 0;
    p->status = WPAD_ERR_OK;
    OSRestoreInterrupts(enabled);

    size = status == WPAD_ERR_OK ? 20 : 42;
    address =
        status == WPAD_ERR_OK ? WM_ADDR_MEM_176C : WM_ADDR_MEM_DEV_CONFIG_0;
    port = p->devType == WPAD_DEV_BALANCE_CHECKER ? 1 : 1 << chan;

    WPADiSendSetReportType(&p->stdCmdQueue, WPAD_FMT_CORE_BTN, p->contReport,
                           __wpadAbortConnectionCallback);
    WPADiSendDPDCSB(&p->stdCmdQueue, FALSE, __wpadAbortConnectionCallback);
    WPADiSendSetPort(&p->stdCmdQueue, port, __wpadAbortConnectionCallback);
    WPADiSendReadData(&p->stdCmdQueue, p->wmReadDataBuf, sizeof(WPADGameInfo),
                      WM_ADDR_MEM_GAME_INFO_0, __wpadAbortConnectionCallback);
    WPADiSendReadData(&p->stdCmdQueue, p->wmReadDataBuf, sizeof(WPADGameInfo),
                      WM_ADDR_MEM_GAME_INFO_1, __wpadAbortConnectionCallback);
    WPADiSendWriteDataCmd(&p->stdCmdQueue, 0xAA, WM_REG_EXTENSION_F0, NULL);
    WPADiSendReadData(&p->stdCmdQueue, p->wmReadDataBuf, 16,
                      WM_REG_MOTION_PLUS_F0, __wpadMotionPlusCallback);
    WPADiSendReadData(&p->stdCmdQueue, p->wmReadDataBuf, size, address,
                      __wpadSetupConnectionCallback);
    WPADiSendGetContStat(&p->stdCmdQueue, NULL, NULL);
}

static s32 __wpadRetrieveChannel(WUDDevInfo* pInfo) {
    BD_ADDR_PTR pAddr;
    s32 i;
    s32 result = WPAD_CHAN_INVALID;

    pAddr = _WUDGetDevAddr(pInfo->devHandle);

    if (memcmp(pInfo->conf.devName, "Nintendo RVL-WBC", 16) == 0) {
        result = WPAD_CHAN3;

        if (__rvl_p_wpadcb[WPAD_CHAN3]->used) {
            btm_remove_acl(pAddr);
            return WPAD_CHAN_INVALID;
        }
    } else {
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            if (WUDIsLatestDevice(i, pAddr) && !_wpadIsUsedChannel[i]) {
                result = i;
                break;
            }

            if (!_wpadIsUsedChannel[i] && result < 0) {
                result = i;
            }
        }
    }

    if (!WUDIsLatestDevice(result, pAddr)) {
        WUDSetDeviceHistory(result, pAddr);
    }

    _wpadIsUsedChannel[result] = TRUE;

    return result;
}

static void __wpadConnectionCallback(WUDDevInfo* pInfo, u8 open) {
    WPADCB* p;
    WPADCommand command;
    UINT8 devHandle = pInfo->devHandle;
    s32 chan;
    BOOL handshake;

    if (open) {
        chan = __wpadRetrieveChannel(pInfo);

        if (chan < 0) {
            return;
        }

        _wpadHandle2PortTable[devHandle] = chan;
        __wpadClearControlBlock(chan);

        p = __rvl_p_wpadcb[chan];

        if (memcmp(pInfo->conf.devName, "Nintendo RVL-CNT", 16) == 0) {
            p->devType = WPAD_DEV_CORE;
            p->dataFormat = WPAD_FMT_CORE_BTN;
        } else if (memcmp(pInfo->conf.devName, "Nintendo RVL-WBC", 16) == 0 &&
                   WUDIsLinkedWBC()) {
            p->devType = WPAD_DEV_BALANCE_CHECKER;
            p->dataFormat = WPAD_FMT_BALANCE_CHECKER;
        } else {
            p->devType = WPAD_DEV_FUTURE;
            p->dataFormat = WPAD_FMT_CORE_BTN;
        }

        p->devHandle = devHandle;
        p->used = TRUE;
        p->status = WPAD_ERR_OK;
        p->radioSensitivity = 100;
        p->sleeping = FALSE;
        p->extState = WPAD_STATE_EXT_UNINITIALIZED;
        p->savedDevType = p->devType;

        WPADiSendReadData(&p->stdCmdQueue, p->wmReadDataBuf, 1,
                          WM_ADDR_MEM_1770, __wpadInitConnectionCallback);

        __VIResetRFIdle();
    } else {
        chan = _wpadHandle2PortTable[devHandle];
        _wpadHandle2PortTable[devHandle] = WUD_DEV_HANDLE_INVALID;

        if (chan != WUD_DEV_HANDLE_INVALID) {
            p = __rvl_p_wpadcb[chan];
            p->status = WPAD_ERR_NO_CONTROLLER;

            if (p->cmdBlkCB != NULL) {
                p->cmdBlkCB(chan, WPAD_ERR_NO_CONTROLLER);
            } else if (p->memBlock.cb != NULL) {
                p->memBlock.cb(chan, WPAD_ERR_NO_CONTROLLER);
            }

            while (WPADiGetCommand(&p->stdCmdQueue, &command)) {
                if (command.cmdCB != NULL) {
                    command.cmdCB(chan, WPAD_ERR_NO_CONTROLLER);
                }

                WPADiPopCommand(&p->stdCmdQueue);
            }

            if (p->samplingBuf != NULL) {
                WPADSetAutoSamplingBuf(chan, p->samplingBuf,
                                       p->samplingBufSize);
            }

            handshake = p->handshakeFinished;
            __wpadClearControlBlock(chan);
            _wpadIsUsedChannel[chan] = FALSE;

            if (handshake && p->connectCB != NULL) {
                p->connectCB(chan, WPAD_ERR_NO_CONTROLLER);
            }
        }
    }
}

static void __wpadReceiveCallback(UINT8 devHandle, UINT8* pReport, UINT16 len) {
    u8 chan;

    if (devHandle > WUD_MAX_DEV_ENTRY) {
        return;
    }

    chan = _wpadHandle2PortTable[devHandle];

    if (chan < WPAD_MAX_CONTROLLERS) {
        WPADiHIDParser(chan, pReport);
    }
}

void WPADGetAccGravityUnit(s32 chan, u32 type, WPADAccGravityUnit* pAcc) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    if (pAcc != NULL) {
        switch (type) {
        case WPAD_ACC_GRAVITY_UNIT_CORE: {
            pAcc->x = p->devConfig.accX1g - p->devConfig.accX0g;
            pAcc->y = p->devConfig.accY1g - p->devConfig.accY0g;
            pAcc->z = p->devConfig.accZ1g - p->devConfig.accZ0g;
            break;
        }

        case WPAD_ACC_GRAVITY_UNIT_FS: {
            pAcc->x = p->extConfig.u.fs.accX1g - p->extConfig.u.fs.accX0g;
            pAcc->y = p->extConfig.u.fs.accY1g - p->extConfig.u.fs.accY0g;
            pAcc->z = p->extConfig.u.fs.accZ1g - p->extConfig.u.fs.accZ0g;
            break;
        }
        }
    }

    OSRestoreInterrupts(enabled);
}

static void __wpadDisconnectCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (status != WPAD_ERR_NO_CONTROLLER) {
        BTA_HhClose(p->devHandle);
    }
}

static void __wpadDisconnectControl(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;

    if (WPADiGetStatus(chan) == WPAD_ERR_NO_CONTROLLER) {
        return;
    }

    enabled = OSDisableInterrupts();

    if (p->sleeping) {
        OSRestoreInterrupts(enabled);
        return;
    }

    p->sleeping = TRUE;
    OSRestoreInterrupts(enabled);

    WPADControlLed(chan, 0, __wpadDisconnectCallback);
}

void WPADDisconnect(s32 chan) {
    if (WPADiGetStatus(chan) != WPAD_ERR_NO_CONTROLLER) {
        WUDSetDeviceHistory(chan, NULL);
        __wpadDisconnectControl(chan);
    }
}

void WPADSetAutoSleepTime(u8 min) {
    BOOL enabled = OSDisableInterrupts();

    _wpadSleepTime = min;

    OSRestoreInterrupts(enabled);
}

void WPADResetAutoSleepTimeCount(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    p->lastControllerDataUpdate = __OSGetSystemTime();

    OSRestoreInterrupts(enabled);
}

s32 WPADProbe(s32 chan, u32* pDevType) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    s32 status;

    enabled = OSDisableInterrupts();

    if (pDevType != NULL) {
        *pDevType = p->devType;
    }

    status = p->status;

    if (status != WPAD_ERR_NO_CONTROLLER) {
        if (p->devType == WPAD_DEV_NOT_FOUND) {
            status = WPAD_ERR_NO_CONTROLLER;
        } else if (!p->handshakeFinished) {
            status = WPAD_ERR_COMMUNICATION_ERROR;
        }
    }

    OSRestoreInterrupts(enabled);
    return status;
}

WPADSamplingCallback WPADSetSamplingCallback(s32 chan,
                                             WPADSamplingCallback pCallback) {

    WPADCB* p;
    BOOL enabled;
    WPADSamplingCallback pOldCallback;

    p = __rvl_p_wpadcb[chan];

    if (_wpadUsedCallback) {
        OSReport("WARNING: Overwritten the callback needed by KPAD.\n");
        OSReport("         Please call KPADSetSamplingCallback instead of "
                 "WPADSetSamplingCallback.\n");
    }

    enabled = OSDisableInterrupts();

    pOldCallback = p->samplingCB;
    p->samplingCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

WPADConnectCallback WPADSetConnectCallback(s32 chan,
                                           WPADConnectCallback pCallback) {

    WPADCB* p;
    BOOL enabled;
    WPADConnectCallback pOldCallback;

    p = __rvl_p_wpadcb[chan];

    if (_wpadUsedCallback) {
        OSReport("WARNING: Overwritten the callback needed by KPAD.\n");
        OSReport("         Please call KPADSetConnectCallback instead of "
                 "WPADSetConnectCallback.\n");
    }

    enabled = OSDisableInterrupts();

    pOldCallback = p->connectCB;
    p->connectCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

WPADExtensionCallback
WPADSetExtensionCallback(s32 chan, WPADExtensionCallback pCallback) {

    WPADCB* p;
    BOOL enabled;
    WPADExtensionCallback pOldCallback;

    p = __rvl_p_wpadcb[chan];
    enabled = OSDisableInterrupts();

    pOldCallback = p->extensionCB;
    p->extensionCB = pCallback;

    OSRestoreInterrupts(enabled);
    return pOldCallback;
}

u32 WPADGetDataFormat(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    u32 format = p->dataFormat;

    OSRestoreInterrupts(enabled);
    return format;
}

s32 WPADSetDataFormat(s32 chan, u32 format) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    s32 status;
    BOOL handshake;
    u32 currFormat;

    enabled = OSDisableInterrupts();

    handshake = p->handshakeFinished;
    status = p->status;
    currFormat = p->dataFormat;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return WPAD_ERR_NO_CONTROLLER;
    }

    if (!handshake) {
        return WPAD_ERR_COMMUNICATION_ERROR;
    }

    if (currFormat == format) {
        return WPAD_ERR_OK;
    }

    if (WPADiSendSetReportType(&p->stdCmdQueue, format, p->contReport, NULL)) {
        enabled = OSDisableInterrupts();
        p->dataFormat = format;
        p->interleaveFlags = 0;
        OSRestoreInterrupts(enabled);

        return WPAD_ERR_OK;
    }

    return WPAD_ERR_COMMUNICATION_ERROR;
}

s32 WPADGetInfo(s32 chan, WPADInfo* pInfo) {
    s32 status = WPADGetInfoAsync(chan, pInfo, __wpadSyncCallback);

    if (status == WPAD_ERR_COMMUNICATION_ERROR) {
        return status;
    }

    OSSleepThread(&__rvl_p_wpadcb[chan]->threadQueue);

    return _wpadInfoResult[chan];
}

static void __wpadInfoCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (p->getInfoCB != NULL) {
        p->getInfoCB(chan, status);
    }

    p->getInfoCB = NULL;
    p->getInfoBusy = FALSE;
}

s32 WPADGetInfoAsync(s32 chan, WPADInfo* pInfo, WPADCallback pCallback) {
    BOOL handshake;
    s32 status;
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    u8 getInfoBusy;

    enabled = OSDisableInterrupts();

    handshake = p->handshakeFinished;
    status = p->status;
    getInfoBusy = p->getInfoBusy;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto _end;
    }

    if (!handshake || getInfoBusy) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
        goto _end;
    }

    enabled = OSDisableInterrupts();

    p->getInfoBusy = TRUE;
    p->getInfoCB = pCallback;

    OSRestoreInterrupts(enabled);

    if (WPADiSendGetContStat(&p->stdCmdQueue, pInfo, __wpadInfoCallback)) {
        status = WPAD_ERR_OK;
        goto _end;
    }

    status = WPAD_ERR_COMMUNICATION_ERROR;

    enabled = OSDisableInterrupts();

    p->getInfoBusy = FALSE;
    p->getInfoCB = NULL;

    OSRestoreInterrupts(enabled);

_end:
    if (status != WPAD_ERR_OK && pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

void WPADControlMotor(s32 chan, u32 command) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = p->status;

    if (status == WPAD_ERR_NO_CONTROLLER) {
        OSRestoreInterrupts(enabled);
        return;
    }

    if (!_wpadRumbleFlag && (command != WPAD_MOTOR_STOP || p->motorRunning != TRUE)) {
        OSRestoreInterrupts(enabled);
        return;
    }

    if (command == WPAD_MOTOR_STOP && p->motorRunning == FALSE ||
        command == WPAD_MOTOR_RUMBLE && p->motorRunning == TRUE) {
        OSRestoreInterrupts(enabled);
        return;
    }

    p->motorRunning = command == WPAD_MOTOR_STOP ? FALSE : TRUE;
    p->motorBusy = TRUE;

    OSRestoreInterrupts(enabled);
}

void WPADEnableMotor(BOOL enable) {
    BOOL enabled = OSDisableInterrupts();
    _wpadRumbleFlag = enable;
    OSRestoreInterrupts(enabled);
}

BOOL WPADIsMotorEnabled(void) {
    BOOL enabled = OSDisableInterrupts();
    BOOL motorEnabled = _wpadRumbleFlag;
    OSRestoreInterrupts(enabled);

    return motorEnabled;
}

s32 WPADControlLed(s32 chan, u8 flags, WPADCallback pCallback) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL success;
    BOOL enabled;
    BOOL handshake;
    s32 status;

    status = WPAD_ERR_OK;

    enabled = OSDisableInterrupts();
    status = p->status;
    handshake = p->handshakeFinished;
    OSRestoreInterrupts(enabled);

    if (status != WPAD_ERR_NO_CONTROLLER) {
        if (!handshake) {
            status = WPAD_ERR_COMMUNICATION_ERROR;
        } else {
            success = WPADiSendSetPort(&p->stdCmdQueue, flags, pCallback);
            status = success ? 0 : WPAD_ERR_COMMUNICATION_ERROR;
        }
    }

    if (status != WPAD_ERR_OK && pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

BOOL WPADSaveConfig(WPADSaveCallback pCallback) {
    BOOL success = TRUE;
    BOOL enabled;
    u8 volume;
    u8 mode;

    if (SCCheckStatus() != SC_STATUS_OK) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();
    volume = _wpadSpeakerVol;
    mode = _wpadRumbleFlag ? SC_MOTOR_ON : SC_MOTOR_OFF;
    OSRestoreInterrupts(enabled);

    success &= SCSetWpadSpeakerVolume(volume);
    success &= SCSetWpadMotorMode(mode);

    if (success) {
        SCFlushAsync(pCallback);
    } else if (pCallback != NULL) {
        pCallback(SC_STATUS_FATAL);
    }

    return success;
}

void WPADRead(s32 chan, WPADStatus* pStatus) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 rxBufIndex = p->rxBufIndex == 0 ? 1 : 0;
    WPADStatus* pRxStatus = (WPADStatus*)p->rxBufs[rxBufIndex];
    u32 size = __wpadFmt2Size(p->dataFormat);

    if (pRxStatus->err != WPAD_ERR_OK) {
        size = sizeof(WPADStatus);
    }

    memcpy(pStatus, pRxStatus, size);

    OSRestoreInterrupts(enabled);
}

void WPADSetAutoSamplingBuf(s32 chan, void* pBuffer, u32 len) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s8 err = p->status == WPAD_ERR_NO_CONTROLLER ? WPAD_ERR_NO_CONTROLLER
                                                 : WPAD_ERR_INVALID;
    u32 size = __wpadFmt2Size(p->dataFormat);
    s32 i;

    if (pBuffer != NULL) {
        memset(pBuffer, 0, size * len);

        for (i = 0; i < len; i++) {
            ((WPADStatus*)((u8*)pBuffer + i * size))->err = err;
        }

        p->samplingBufIndex = -1;
        p->samplingBufSize = len;
    }

    p->samplingBuf = pBuffer;

    OSRestoreInterrupts(enabled);
}

void WPADiExcludeButton(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 rxBufIndex = p->rxBufIndex == 0 ? 1 : 0;
    WPADStatus* pStatus = (WPADStatus*)p->rxBufs[rxBufIndex];
    WPADCLStatus* pStatusCL;
    WPADTRStatus* pStatusTR;

    if ((pStatus->button & (WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)) ==
        (WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)) {
        pStatus->button &= ~WPAD_BUTTON_RIGHT;
    }

    if ((pStatus->button & (WPAD_BUTTON_UP | WPAD_BUTTON_DOWN)) ==
        (WPAD_BUTTON_UP | WPAD_BUTTON_DOWN)) {
        pStatus->button &= ~WPAD_BUTTON_DOWN;
    }

    if (p->dataFormat == WPAD_FMT_CLASSIC_BTN ||
        p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC ||
        p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC_DPD ||
        p->dataFormat == WPAD_FMT_GUITAR || p->dataFormat == WPAD_FMT_DRUM ||
        p->dataFormat == WPAD_FMT_TAIKO) {
        pStatusCL = (WPADCLStatus*)pStatus;

        if ((pStatusCL->clButton &
             (WPAD_BUTTON_CL_LEFT | WPAD_BUTTON_CL_RIGHT)) ==
            (WPAD_BUTTON_CL_LEFT | WPAD_BUTTON_CL_RIGHT)) {
            pStatusCL->clButton &= ~WPAD_BUTTON_CL_RIGHT;
        }

        if ((pStatusCL->clButton & (WPAD_BUTTON_CL_UP | WPAD_BUTTON_CL_DOWN)) ==
            (WPAD_BUTTON_CL_UP | WPAD_BUTTON_CL_DOWN)) {
            pStatusCL->clButton &= ~WPAD_BUTTON_CL_DOWN;
        }
    }

    if (p->dataFormat == WPAD_FMT_TRAIN) {
        pStatusTR = (WPADTRStatus*)pStatus;

        if ((pStatusTR->trButton &
             (WPAD_BUTTON_CL_LEFT | WPAD_BUTTON_CL_RIGHT)) ==
            (WPAD_BUTTON_CL_LEFT | WPAD_BUTTON_CL_RIGHT)) {
            pStatusTR->trButton &= ~WPAD_BUTTON_CL_RIGHT;
        }

        if ((pStatusTR->trButton & (WPAD_BUTTON_CL_UP | WPAD_BUTTON_CL_DOWN)) ==
            (WPAD_BUTTON_CL_UP | WPAD_BUTTON_CL_DOWN)) {
            pStatusTR->trButton &= ~WPAD_BUTTON_CL_DOWN;
        }
    }

    OSRestoreInterrupts(enabled);
}

void WPADiCopyOut(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 rxBufIndex = p->rxBufIndex == 0 ? 1 : 0;
    WPADStatus* pStatus = (WPADStatus*)p->rxBufs[rxBufIndex];
    u32 size = __wpadFmt2Size(p->dataFormat);
    u8* pDst;

    if (p->samplingBuf != NULL) {
        if (++p->samplingBufIndex >= p->samplingBufSize) {
            p->samplingBufIndex = 0;
        }

        pDst = (u8*)p->samplingBuf + p->samplingBufIndex * size;

        if (pStatus->err != WPAD_ERR_OK) {
            size = sizeof(WPADStatus);
        }

        memcpy(pDst, pStatus, size);
    }

    if (p->samplingCB != NULL) {
        p->samplingCB(chan);
    }

    p->copyOutCount++;

    OSRestoreInterrupts(enabled);
}

BOOL WPADIsSpeakerEnabled(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    BOOL spkEnabled = p->wpInfo.speaker;

    OSRestoreInterrupts(enabled);
    return spkEnabled;
}

s32 WPADControlSpeaker(s32 chan, u32 command, WPADCallback pCallback) {
    WPADCB* p;
    BOOL enabled;
    BOOL spkEnable;
    BOOL handshake;
    s32 status;

    // clang-format off
    u8 config[SPK_CONFIG_SIZE] = {0x00,
                                  0x00,                            // 4-bit ADPCM
                                  0xD0, 0x07,                      // 3000Hz (little-endian)
                                  WPAD_MAX_SPEAKER_VOLUME / 2 + 1, // Default volume
                                  0x0C, 0x0E                       // ???
    };
    // clang-format on

    p = __rvl_p_wpadcb[chan];

    enabled = OSDisableInterrupts();

    spkEnable = p->wpInfo.speaker;
    status = p->status;
    handshake = p->handshakeFinished;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto _end;
    }

    if (!handshake) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
        goto _end;
    }

    if (command == WPAD_SPEAKER_OFF) {
        if (!spkEnable) {
            status = WPAD_ERR_OK;
        } else {
            enabled = OSDisableInterrupts();

            if (WPADiIsAvailableCmdQueue(&p->stdCmdQueue, 5)) {
                WPADiSendMuteSpeaker(&p->stdCmdQueue, TRUE, NULL);

                WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x01, WM_REG_SPEAKER_01,
                                      NULL);
                WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x00, WM_REG_SPEAKER_09,
                                      NULL);

                WPADiSendEnableSpeaker(&p->stdCmdQueue, FALSE, NULL);

                WPADiSendGetContStat(&p->stdCmdQueue, NULL, pCallback);

                OSRestoreInterrupts(enabled);
                return WPAD_ERR_OK;
            }

            status = WPAD_ERR_COMMUNICATION_ERROR;
            OSRestoreInterrupts(enabled);
        }
    } else {
        switch (command) {
        case WPAD_SPEAKER_ON:
        case WPAD_SPEAKER_5: {
            enabled = OSDisableInterrupts();

            if (WPADiIsAvailableCmdQueue(&p->stdCmdQueue, 7)) {
                WPADiSendEnableSpeaker(&p->stdCmdQueue, TRUE, NULL);
                WPADiSendMuteSpeaker(&p->stdCmdQueue, TRUE, NULL);

                WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x01, WM_REG_SPEAKER_09,
                                      NULL);
                // Sends 0x80 instead of 0x08?
                WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x80, WM_REG_SPEAKER_01,
                                      NULL);

                config[4] = _wpadSpeakerVol;

                WPADiSendWriteData(&p->stdCmdQueue, &config, SPK_CONFIG_SIZE,
                                   WM_REG_SPEAKER_01, NULL);

                WPADiSendMuteSpeaker(&p->stdCmdQueue, FALSE, NULL);

                WPADiSendGetContStat(&p->stdCmdQueue, NULL, pCallback);

                OSRestoreInterrupts(enabled);
                return WPAD_ERR_OK;
            }

            status = WPAD_ERR_COMMUNICATION_ERROR;

            OSRestoreInterrupts(enabled);
            break;
        }

        case WPAD_SPEAKER_MUTE: {
            if (!WPADiSendMuteSpeaker(&p->stdCmdQueue, TRUE, pCallback)) {
                status = WPAD_ERR_COMMUNICATION_ERROR;
                break;
            }

            return WPAD_ERR_OK;
        }

        case WPAD_SPEAKER_UNMUTE: {
            if (!WPADiSendMuteSpeaker(&p->stdCmdQueue, FALSE, pCallback)) {
                status = WPAD_ERR_COMMUNICATION_ERROR;
                break;
            }

            return WPAD_ERR_OK;
        }

        case WPAD_SPEAKER_PLAY: {
            if (!WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x01, WM_REG_SPEAKER_08,
                                       pCallback)) {

                status = WPAD_ERR_COMMUNICATION_ERROR;
                break;
            }

            return WPAD_ERR_OK;
        }
        }
    }

_end:
    if (pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

u8 WPADGetSpeakerVolume(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 volume = _wpadSpeakerVol;
    OSRestoreInterrupts(enabled);
    return volume;
}

void WPADSetSpeakerVolume(u8 volume) {
    BOOL enabled = OSDisableInterrupts();
    _wpadSpeakerVol = __ClampSpeakerVolume(volume);
    OSRestoreInterrupts(enabled);
}

u16 _WPADGetModuleBufferStatus(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = p->status;
    s8 devHandle = p->devHandle;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return 0;
    }

    return _WUDGetQueuedSize(devHandle);
}

u16 _WPADGetStackBufferStatus(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = p->status;
    s8 devHandle = p->devHandle;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return 0;
    }

    return _WUDGetNotAckedSize(devHandle);
}

static BOOL __wpadIsBusyStream(s32 chan) {
    BOOL enabled;
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8 radioQuality;
    u8 devType;
    u8 bufferStatus;
    s8 queueSize;
    u16 stackBufferStatus;
    u8 audioFrames;
    u8 linkNumber;

    enabled = OSDisableInterrupts();

    radioQuality = p->radioQuality;
    devType = p->devType;
    bufferStatus = WUDGetBufferStatus();
    queueSize = __GetCmdNumber(&p->stdCmdQueue);
    _WPADGetModuleBufferStatus(chan);
    stackBufferStatus = _WPADGetStackBufferStatus(chan);
    audioFrames = p->audioFrames;
    linkNumber = _WUDGetLinkNumber();

    OSRestoreInterrupts(enabled);

    if (radioQuality != WPAD_RADIO_QUALITY_GOOD || stackBufferStatus > 3 ||
        bufferStatus == 10 || bufferStatus >= linkNumber * 2 + 2 ||
        devType == WPAD_DEV_UNKNOWN || queueSize >= 21 || audioFrames >= 1) {
        return TRUE;
    }

    return FALSE;
}

BOOL WPADCanSendStreamData(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    BOOL handshake;
    s32 status;

    enabled = OSDisableInterrupts();
    status = p->status;
    handshake = p->handshakeFinished;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER || !handshake || __wpadIsBusyStream(chan)) {

        return FALSE;
    } else {
        return TRUE;
    }
}

s32 WPADSendStreamData(s32 chan, void* pData, u16 len) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    BOOL handshake;
    s32 status;

    enabled = OSDisableInterrupts();
    status = p->status;
    handshake = p->handshakeFinished;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return WPAD_ERR_NO_CONTROLLER;
    }

    if (!handshake) {
        return WPAD_ERR_COMMUNICATION_ERROR;
    }

    if (__wpadIsBusyStream(chan)) {
        return WPAD_ERR_COMMUNICATION_ERROR;
    }

    if (!WPADiSendStreamData(&p->stdCmdQueue, pData, len)) {
        return WPAD_ERR_COMMUNICATION_ERROR;
    }

    enabled = OSDisableInterrupts();
    p->audioFrames++;
    OSRestoreInterrupts(enabled);

    return WPAD_ERR_OK;
}

u8 WPADGetDpdSensitivity(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 sense = _wpadDpdSense;

    OSRestoreInterrupts(enabled);
    return sense;
}

BOOL WPADIsDpdEnabled(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    BOOL dpdEnabled = p->wpInfo.dpd;

    OSRestoreInterrupts(enabled);
    return dpdEnabled;
}

static void __wpadDpdCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->currentDpdCommand = p->pendingDpdCommand;
    p->dpdBusy = 0;
    p->wpInfo.dpd = p->pendingDpdCommand != 0;
}

s32 WPADControlDpd(s32 chan, u32 command, WPADCallback pCallback) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    BOOL dpdEnabled;
    BOOL handshake;
    u8 currCmd;
    u8 pendingCmd;
    s32 status;

    // clang-format off
    static const u8 cfg1[WPAD_MAX_DPD_SENS][DPD_CONFIG1_SIZE] = {
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0x64, 0x00, 254},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0x96, 0x00, 180},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0xAA, 0x00, 100},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0xC8, 0x00,  54},
        {0x07, 0x00, 0x00, 0x71, 0x01, 0x00, 0x72, 0x00,  32}
    };
    // clang-format on

    // clang-format off
    static const u8 cfg2[WPAD_MAX_DPD_SENS][DPD_CONFIG2_SIZE] = {
        {0xFD, 0x05},
        {0xB3, 0x04},
        {0x63, 0x03},
        {0x35, 0x03},
        {0x1F, 0x03}
    };
    // clang-format on

    enabled = OSDisableInterrupts();

    dpdEnabled = p->wpInfo.dpd;
    currCmd = p->currentDpdCommand;
    pendingCmd = p->pendingDpdCommand;
    status = p->status;
    handshake = p->handshakeFinished;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto _end;
    }

    if (!handshake) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
        goto _end;
    }

    if (command == WPAD_DPD_DISABLE) {
        if (!dpdEnabled) {
            status = WPAD_ERR_OK;
        } else {
            enabled = OSDisableInterrupts();

            if (WPADiIsAvailableCmdQueue(&p->stdCmdQueue, 3)) {
                p->pendingDpdCommand = command;

                WPADiSendEnableDPD(&p->stdCmdQueue, FALSE, NULL);
                WPADiSendDPDCSB(&p->stdCmdQueue, FALSE, &__wpadDpdCallback);

                WPADiSendGetContStat(&p->stdCmdQueue, NULL, pCallback);

                OSRestoreInterrupts(enabled);
                return WPAD_ERR_OK;
            }

            status = WPAD_ERR_COMMUNICATION_ERROR;

            OSRestoreInterrupts(enabled);
        }
    } else if (command != pendingCmd) {
        enabled = OSDisableInterrupts();

        if (WPADiIsAvailableCmdQueue(&p->stdCmdQueue, 8)) {
            p->pendingDpdCommand = command;
            p->dpdBusy = 1;

            WPADiSendEnableDPD(&p->stdCmdQueue, TRUE, NULL);
            WPADiSendDPDCSB(&p->stdCmdQueue, TRUE, NULL);

            WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x01, WM_REG_DPD_30, NULL);

            WPADiSendWriteData(&p->stdCmdQueue, cfg1[_wpadDpdSense - 1],
                               DPD_CONFIG1_SIZE, WM_REG_DPD_CONFIG_BLOCK_1,
                               NULL);

            WPADiSendWriteData(&p->stdCmdQueue, cfg2[_wpadDpdSense - 1],
                               DPD_CONFIG2_SIZE, WM_REG_DPD_CONFIG_BLOCK_2,
                               NULL);

            WPADiSendWriteDataCmd(&p->stdCmdQueue, command,
                                  WM_REG_DPD_DATA_FORMAT, NULL);
            WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x08, WM_REG_DPD_30,
                                  &__wpadDpdCallback);

            WPADiSendGetContStat(&p->stdCmdQueue, NULL, pCallback);

            OSRestoreInterrupts(enabled);
            return WPAD_ERR_OK;
        }

        status = WPAD_ERR_COMMUNICATION_ERROR;

        OSRestoreInterrupts(enabled);
    }

_end:
    if (pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

s32 WPADControlBLC(s32 chan, u8 command, WPADCallback pCallback) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;
    BOOL handshake;
    s32 status;
    u8 buf[7];

    enabled = OSDisableInterrupts();
    status = p->status;
    handshake = p->handshakeFinished;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto _end;
    }

    if (!handshake || !WUDIsLinkedWBC()) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
        goto _end;
    }

    buf[0] = buf[1] = buf[2] = 0xAA;
    buf[3] = 0x55;
    buf[4] = buf[5] = buf[6] = command;

    enabled = OSDisableInterrupts();

    switch (command) {
    case 0xAA:
        if (WPADiIsAvailableCmdQueue(&p->stdCmdQueue, 4)) {
            WPADWriteExtReg(chan, buf, 7, WPAD_EXT_REG_EXTENSION, 0xF1, NULL);
            WPADWriteExtReg(chan, buf, 1, WPAD_EXT_REG_EXTENSION, 0xF1, NULL);
            WPADWriteExtReg(chan, buf, 1, WPAD_EXT_REG_EXTENSION, 0xF1, NULL);
            WPADWriteExtReg(chan, buf, 1, WPAD_EXT_REG_EXTENSION, 0xF1,
                            pCallback);

            OSRestoreInterrupts(enabled);
            return WPAD_ERR_OK;
        }

        status = WPAD_ERR_COMMUNICATION_ERROR;
        break;

    case 0x55:
        status = WPADWriteExtReg(chan, buf, 7, WPAD_EXT_REG_EXTENSION, 0xF1,
                                 pCallback);

        if (status == WPAD_ERR_OK) {
            OSRestoreInterrupts(enabled);
            return WPAD_ERR_OK;
        }
        break;

    case 0x00:
        status = WPADWriteExtReg(chan, buf, 1, WPAD_EXT_REG_EXTENSION, 0xF1,
                                 pCallback);

        if (status == WPAD_ERR_OK) {
            OSRestoreInterrupts(enabled);
            return WPAD_ERR_OK;
        }
        break;

    default:
        status = WPAD_ERR_COMMUNICATION_ERROR;
        break;
    }

    OSRestoreInterrupts(enabled);

_end:
    if (pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

// Mode of the MotionPlus
u8 WPADiGetMplsStatus(s32 chan) {
    u8 mode = WPAD_DEV_MODE_NORMAL;
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    if (IS_MOTION_PLUS(p->devType)) {
        mode = p->devMode;
    }

    OSRestoreInterrupts(enabled);

    return mode;
}

// States of the change of the MotionPlus mode
enum {
    MP_MODE_STATE_IDLE,
    MP_MODE_STATE_CHECK,
    MP_MODE_STATE_START_NORMAL,
    MP_MODE_STATE_INITIALIZED,
    MP_MODE_STATE_MODE_WRITTEN,
    MP_MODE_STATE_START_CERT,
    MP_MODE_STATE_RETRY,
    MP_MODE_STATE_NORMAL_WRITTEN,
    MP_MODE_STATE_CERT_WRITTEN,
};

static void __wpadMplsCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADCallback pCallback;
    u32 address;
    u8 retry;

    switch (p->mpModeState) {
    case MP_MODE_STATE_IDLE:
        break;

    case MP_MODE_STATE_CHECK:
        if (status == WPAD_ERR_OK) {
            if (!IS_MOTION_PLUS(p->mpModeReadBuf[1])) {
                retry = --p->mpModeRetryCount;

                if (retry == 0) {
                    status = WPAD_ERR_TRANSFER;
                    break;
                }

                if (retry > 1) {
                    p->mpModeReadAddress = WM_REG_MOTION_PLUS_DEV_MODE;
                } else {
                    p->mpModeReadAddress = WM_REG_EXTENSION_DEV_MODE;
                }

                status = !WPADiSendReadData(&p->stdCmdQueue, p->mpModeReadBuf,
                                            sizeof(p->mpModeReadBuf),
                                            p->mpModeReadAddress, __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
                break;
            }

            address = (p->mpModeReadAddress & 0xFFFFFF00) | 0xF0;

            if (address == WM_REG_MOTION_PLUS_F0) {
                p->mpModeState = MP_MODE_STATE_INITIALIZED;
                status = !WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x55, address,
                                                __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
            } else if (p->mpModeReadBuf[0] == p->mpModeRequest) {
                p->mpModeState = MP_MODE_STATE_IDLE;
            } else if (--p->mpModeRetryCount != 0) {
                p->mpModeReadAddress = WM_REG_EXTENSION_DEV_MODE;
                status = !WPADiSendReadData(&p->stdCmdQueue, p->mpModeReadBuf,
                                            sizeof(p->mpModeReadBuf),
                                            p->mpModeReadAddress, __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
            } else {
                p->mpModeState = MP_MODE_STATE_RETRY;
                status = !WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x00,
                                                WM_REG_EXTENSION_DEV_MODE,
                                                __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
            }
        } else if (status == WPAD_ERR_TRANSFER && p->mpModeRetryCount != 0) {
            p->mpModeRetryCount--;

            if (p->mpModeRetryCount > 1) {
                p->mpModeReadAddress = WM_REG_MOTION_PLUS_DEV_MODE;
            } else {
                p->mpModeReadAddress = WM_REG_EXTENSION_DEV_MODE;
            }

            status = !WPADiSendReadData(&p->stdCmdQueue, p->mpModeReadBuf,
                                        sizeof(p->mpModeReadBuf),
                                        p->mpModeReadAddress, __wpadMplsCallback)
                         ? WPAD_ERR_COMMUNICATION_ERROR
                         : WPAD_ERR_OK;
        }
        break;

    case MP_MODE_STATE_START_NORMAL:
        if (status == WPAD_ERR_OK) {
            if (IS_MOTION_PLUS(p->mpModeReadBuf[1])) {
                p->mpModeState = MP_MODE_STATE_NORMAL_WRITTEN;
                status = !WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x00,
                                                WM_REG_EXTENSION_DEV_MODE,
                                                __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
            } else {
                status = WPAD_ERR_TRANSFER;
            }
        }
        break;

    case MP_MODE_STATE_INITIALIZED:
        if (status == WPAD_ERR_OK) {
            p->mpModeState = MP_MODE_STATE_MODE_WRITTEN;
            status = !WPADiSendWriteDataCmd(&p->stdCmdQueue, p->mpModeRequest,
                                            WM_REG_MOTION_PLUS_DEV_MODE,
                                            __wpadMplsCallback)
                         ? WPAD_ERR_COMMUNICATION_ERROR
                         : WPAD_ERR_OK;
        }
        break;

    case MP_MODE_STATE_MODE_WRITTEN:
        if (status == WPAD_ERR_OK) {
            p->UNK_0x93A = TRUE;
            p->mpModeState = MP_MODE_STATE_IDLE;
        }
        break;

    case MP_MODE_STATE_START_CERT:
        if (status == WPAD_ERR_OK) {
            if (IS_MOTION_PLUS(p->mpModeReadBuf[1])) {
                p->mpModeState = MP_MODE_STATE_CERT_WRITTEN;
                status = !WPADiSendWriteDataCmd(&p->stdCmdQueue, 0x00,
                                                WM_REG_EXTENSION_F2,
                                                __wpadMplsCallback)
                             ? WPAD_ERR_COMMUNICATION_ERROR
                             : WPAD_ERR_OK;
            } else {
                status = WPAD_ERR_TRANSFER;
            }
        }
        break;

    case MP_MODE_STATE_RETRY:
        if (status == WPAD_ERR_OK) {
            p->mpModeRetryCount = 4;
            p->mpModeState = MP_MODE_STATE_CHECK;
            status = !WPADiSendReadData(&p->stdCmdQueue, p->mpModeReadBuf, 1,
                                        WM_REG_MOTION_PLUS_ID_BYTE, __wpadMplsCallback)
                         ? WPAD_ERR_COMMUNICATION_ERROR
                         : WPAD_ERR_OK;
        }
        break;

    case MP_MODE_STATE_NORMAL_WRITTEN:
        status = WPAD_ERR_OK;

        // FALLTHROUGH
    case MP_MODE_STATE_CERT_WRITTEN:
        p->mpModeState = MP_MODE_STATE_IDLE;
        break;
    }

    if (p->mpModeState == MP_MODE_STATE_IDLE || status != WPAD_ERR_OK) {
        pCallback = p->mpModeCB;
        p->mpModeBusy = FALSE;
        p->mpModeCB = NULL;

        if (pCallback != NULL) {
            pCallback(chan, status);
        }
    }
}

s32 WPADiControlMpls(s32 chan, u8 mode, WPADCallback pCallback) {
    BOOL enabled;
    WPADCB* p = __rvl_p_wpadcb[chan];
    s32 status;
    BOOL handshake;
    u32 devType;
    u8 devMode;
    u8 busy;

    enabled = OSDisableInterrupts();

    devType = p->devType;
    devMode = p->devMode;
    status = p->status;
    handshake = p->handshakeFinished;
    busy = p->mpModeCB != NULL ? TRUE : p->mpModeBusy;

    if (status == WPAD_ERR_NO_CONTROLLER) {
    } else if (!handshake || busy) {
        status = WPAD_ERR_COMMUNICATION_ERROR;
    } else if (p->certResult < 0) {
        status = WPAD_ERR_INVALID;
    } else if (mode == devMode) {
        status = WPAD_ERR_OK;
    } else if ((IS_MOTION_PLUS(devType) && (mode == 0 || mode == 0x80)) ||
               (!IS_MOTION_PLUS(devType) &&
                (mode == WPAD_DEV_MODE_MPLS_PT_MAIN ||
                 mode == WPAD_DEV_MODE_MPLS_PT_FS ||
                 mode == WPAD_DEV_MODE_MPLS_PT_CLASSIC))) {

        if (mode == 0x80 && p->mplsUptimeMs < 200) {
            status = WPAD_ERR_COMMUNICATION_ERROR;
        } else {
            p->mpModeRequest = mode;
            p->mpModeRetryCount = 4;

            switch (mode) {
            case 0:
                p->mpModeState = MP_MODE_STATE_START_NORMAL;
                p->mpModeReadAddress = WM_REG_EXTENSION_DEV_MODE;
                break;

            case 0x80:
                p->mpModeState = MP_MODE_STATE_START_CERT;
                p->mpModeReadAddress = WM_REG_EXTENSION_DEV_MODE;
                break;

            default:
                p->mpModeState = MP_MODE_STATE_CHECK;
                p->mpModeReadAddress = WM_REG_MOTION_PLUS_DEV_MODE;
                break;
            }

            if (!WPADiSendReadData(&p->stdCmdQueue, p->mpModeReadBuf,
                                   sizeof(p->mpModeReadBuf),
                                   p->mpModeReadAddress, __wpadMplsCallback)) {
                status = WPAD_ERR_COMMUNICATION_ERROR;
            } else {
                p->mpModeBusy = TRUE;
                p->mpModeCB = pCallback;
                OSRestoreInterrupts(enabled);
                return WPAD_ERR_OK;
            }
        }
    } else {
        status = WPAD_ERR_INVALID;
    }

    OSRestoreInterrupts(enabled);

    if (pCallback != NULL) {
        pCallback(chan, status);
    }

    return status;
}

// Copies the calibration of the MotionPlus
void WPADiGetMplsCalibration(s32 chan, WPADMPConfig* pFast, WPADMPConfig* pSlow) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();

    if (pFast != NULL && pSlow != NULL) {
        *pFast = p->extConfig.mp.fast;
        *pSlow = p->extConfig.mp.slow;
    }

    OSRestoreInterrupts(enabled);
}

BOOL WPADiSendSetPort(WPADCommandQueue* pQueue, u8 port,
                      WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_SET_PORT;
    command.dataLength = RPT11_SIZE;
    command.dataBuf[RPT11_LED] = port << 4;
    command.cmdCB = pCallback;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendSetReportType(WPADCommandQueue* pQueue, s32 format,
                            BOOL contReport, WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_SET_DATA_REPORT_MODE;
    command.dataLength = RPT12_SIZE;
    command.dataBuf[RPT12_CONT_REPORT] = contReport ? 0 : 4;
    command.cmdCB = pCallback;

    switch (format) {
    case WPAD_FMT_CORE_BTN:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN;
        break;

    case WPAD_FMT_CORE_BTN_ACC:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC;
        break;

    case WPAD_FMT_CORE_BTN_ACC_DPD:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD12;
        break;

    case WPAD_FMT_FS_BTN:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_EXT8;
        break;

    case WPAD_FMT_FS_BTN_ACC:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_EXT16;
        break;

    case WPAD_FMT_FS_BTN_ACC_DPD:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_CLASSIC_BTN:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_EXT8;
        break;

    case WPAD_FMT_CLASSIC_BTN_ACC:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_EXT16;
        break;

    case WPAD_FMT_CLASSIC_BTN_ACC_DPD:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_BTN_ACC_DPD_EXTENDED:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD18_1;
        break;

    case WPAD_FMT_TRAIN:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_EXT8;
        break;

    case WPAD_FMT_GUITAR:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_DRUM:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_TURNTABLE:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_BULK:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_EXT16;
        break;

    case WPAD_FMT_20:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_EXT16;
        break;

    case WPAD_FMT_BALANCE_CHECKER:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_EXT19;
        break;

    case WPAD_FMT_VSM:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_EXT16;
        break;

    case WPAD_FMT_TAIKO:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;

    case WPAD_FMT_MOTION_PLUS:
        command.dataBuf[RPT12_DATA_REPORT_MODE] = RPTID_DATA_BTN_ACC_DPD10_EXT9;
        break;
    }

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendEnableDPD(WPADCommandQueue* pQueue, BOOL enable,
                        WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_ENABLE_DPD;
    command.dataLength = RPT13_SIZE;
    command.dataBuf[RPT13_DPD_ENABLE] = enable ? 4 : 0;
    command.cmdCB = pCallback;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendEnableSpeaker(WPADCommandQueue* pQueue, BOOL enable,
                            WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_ENABLE_SPEAKER;
    command.dataLength = RPT14_SIZE;
    command.dataBuf[RPT14_SPEAKER_ENABLE] = enable ? 4 : 0;
    command.cmdCB = pCallback;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendGetContStat(WPADCommandQueue* pQueue, WPADInfo* pInfo,
                          WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_REQUEST_STATUS;
    command.dataLength = RPT15_SIZE;
    command.dataBuf[0] = 0;
    command.cmdCB = pCallback;
    command.statusReportOut = pInfo;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendWriteDataCmd(WPADCommandQueue* pQueue, u8 cmd, u32 addr,
                           WPADCallback pCallback) {

    return WPADiSendWriteData(pQueue, &cmd, sizeof(u8), addr, pCallback);
}

BOOL WPADiSendWriteData(WPADCommandQueue* pQueue, const void* pSrc, u32 len,
                        u32 addr, WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;
    u8 packedLen = len & 31;

    command.reportID = RPTID_WRITE_DATA;
    command.dataLength = RPT16_SIZE;
    command.cmdCB = pCallback;
    memcpy(&command.dataBuf[RPT16_DATA_DST_ADDRESS], &addr, sizeof(u32));
    memcpy(&command.dataBuf[RPT16_DATA_LENGTH], &packedLen, sizeof(u8));
    memcpy(&command.dataBuf[RPT16_DATA], pSrc, len);

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendReadData(WPADCommandQueue* pQueue, void* pDst, u16 len, u32 addr,
                       WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_READ_DATA;
    command.dataLength = RPT17_SIZE;
    command.cmdCB = pCallback;
    memcpy(&command.dataBuf[RPT17_DATA_SRC_ADDRESS], &addr, sizeof(u32));
    memcpy(&command.dataBuf[RPT17_DATA_LENGTH], &len, sizeof(u16));
    command.dstBuf = pDst;
    command.readLength = len;
    command.readAddress = addr;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendStreamData(WPADCommandQueue* pQueue, const void* pData, u16 len) {
    BOOL success;
    WPADCommand command;
    u8 packedLen = len << 3;

    command.reportID = RPTID_SEND_SPEAKER_DATA;
    command.dataLength = sizeof(command.dataBuf);
    command.dataBuf[RPT18_DATA_LENGTH] = packedLen;
    command.cmdCB = NULL;
    memcpy(&command.dataBuf[RPT18_DATA], pData, len);

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendMuteSpeaker(WPADCommandQueue* pQueue, BOOL mute,
                          WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_MUTE_SPEAKER;
    command.dataLength = RPT19_SIZE;
    command.dataBuf[RPT19_SPEAKER_MUTE] = mute ? 4 : 0;
    command.cmdCB = pCallback;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiSendDPDCSB(WPADCommandQueue* pQueue, BOOL enable,
                     WPADCallback pCallback) {
    BOOL success;
    WPADCommand command;

    command.reportID = RPTID_SEND_DPD_CSB;
    command.dataLength = RPT1A_SIZE;
    command.dataBuf[RPT1A_DPD_CSB] = enable ? 4 : 0;
    command.cmdCB = pCallback;

    success = WPADiPushCommand(pQueue, command);
    return success;
}

BOOL WPADiIsAvailableCmdQueue(const WPADCommandQueue* pQueue, s8 num) {
    s8 queueSize = __GetCmdNumber(pQueue);

    if ((u32)(queueSize + num) <= pQueue->capacity - 1) {
        return TRUE;
    } else {
        return FALSE;
    }
}

static s8 __GetCmdNumber(const WPADCommandQueue* pQueue) {
    BOOL enabled;
    s8 remain;

    enabled = OSDisableInterrupts();

    remain = pQueue->back - pQueue->front;
    if (remain < 0) {
        remain = (s8)(remain + (s32)pQueue->capacity);
    }

    OSRestoreInterrupts(enabled);

    return remain;
}

void WPADiClearQueue(WPADCommandQueue* pQueue) {
    BOOL enabled = OSDisableInterrupts();

    pQueue->front = 0;
    pQueue->back = 0;
    memset(pQueue->buffer, 0, pQueue->capacity * sizeof(WPADCommand));

    OSRestoreInterrupts(enabled);
}

BOOL WPADiPushCommand(WPADCommandQueue* pQueue, WPADCommand command) {
    BOOL enabled = OSDisableInterrupts();

    if (pQueue->capacity - 1 == __GetCmdNumber(pQueue)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    // @bug Useless memset
    memset(&pQueue->buffer[pQueue->back], 0, sizeof(WPADCommand));
    memcpy(&pQueue->buffer[pQueue->back], &command, sizeof(WPADCommand));

    pQueue->back = pQueue->back == pQueue->capacity - 1 ? 0 : pQueue->back + 1;

    OSRestoreInterrupts(enabled);

    return TRUE;
}

BOOL WPADiGetCommand(const WPADCommandQueue* pQueue, WPADCommand* pCommand) {
    BOOL enabled = OSDisableInterrupts();
    s8 remain = (s8)(pQueue->back - pQueue->front);

    if (remain < 0) {
        remain = (s8)(remain + pQueue->capacity);
    }

    OSRestoreInterrupts(enabled);

    if (remain == 0) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();

    memcpy(pCommand, &pQueue->buffer[pQueue->front], sizeof(WPADCommand));

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL WPADiPopCommand(WPADCommandQueue* pQueue) {
    BOOL enabled = OSDisableInterrupts();

    if (__GetCmdNumber(pQueue) == 0) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    memset(&pQueue->buffer[pQueue->front], 0, sizeof(WPADCommand));

    pQueue->front =
        pQueue->front == pQueue->capacity - 1 ? 0 : pQueue->front + 1;

    OSRestoreInterrupts(enabled);

    return TRUE;
}

BOOL WPADIsUsedCallbackByKPAD(void) {
    return _wpadUsedCallback;
}

void WPADSetCallbackByKPAD(BOOL used) {
    _wpadUsedCallback = used;
}

static void __wpadCertFailed(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->certResult = -1;
    p->certBusy = FALSE;
    p->certChallenge = -1;
    p->certStage = -1;
    p->certWait = 0;
    p->certRetryCount = 0;
    p->certWorkCount = 0;
    memset(p->certParamX, 0, sizeof(p->certParamX));
    memset(p->certParamY, 0, sizeof(p->certParamY));
    memset(p->certWork, 0, sizeof(p->certWork));
    p->certWork[0] = 1;
    p->certParamY[0] = 1;
    p->certParamX[0] = 1;
    p->certParamOffset = 0;
    p->certPassed = -1;
    p->devType = WPAD_DEV_NOT_SUPPORTED;

    if (p->extensionCB != NULL) {
        p->extensionCB(chan, WPAD_DEV_NOT_SUPPORTED);
    }
}

// certParamX = certWork % certn, at most 80 microseconds each time
static void __wpadCertCalcModX(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u32 num[WPAD_MP_CERT_WORK_SIZE];
    OSTick start = OSGetTime();
    int bits = LINTMsb(certn.word);
    int workBits;

    do {
        workBits = LINTMsb(p->certWork);

        if (workBits > bits) {
            LINTLshift(num, certn.word, workBits - bits - 1);

            if (LINTCmp(p->certWork, num) >= 0) {
                LINTSub(p->certWork, p->certWork, num);
            }
        } else {
            if (LINTCmp(p->certWork, certn.word) >= 0) {
                LINTSub(p->certWork, p->certWork, certn.word);
            }

            memcpy(p->certParamX, p->certWork, sizeof(p->certParamX));
            p->certStage = 9;
        }
    } while (OS_TICKS_TO_USEC((OSTick)OSGetTime() - start) < 80);

    p->certBusy = FALSE;
    p->certWait = 0;
}

// certParamY = certWork % certn, at most 80 microseconds each time
static void __wpadCertCalcModY(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u32 num[WPAD_MP_CERT_WORK_SIZE];
    OSTick start = OSGetTime();
    int bits = LINTMsb(certn.word);
    int workBits;

    do {
        workBits = LINTMsb(p->certWork);

        if (workBits > bits) {
            LINTLshift(num, certn.word, workBits - bits - 1);

            if (LINTCmp(p->certWork, num) >= 0) {
                LINTSub(p->certWork, p->certWork, num);
            }
        } else {
            if (LINTCmp(p->certWork, certn.word) >= 0) {
                LINTSub(p->certWork, p->certWork, certn.word);
            }

            memcpy(p->certParamY, p->certWork, sizeof(p->certParamY));
            p->certStage = 11;
        }
    } while (OS_TICKS_TO_USEC((OSTick)OSGetTime() - start) < 80);

    p->certBusy = FALSE;
    p->certWait = 0;
}

static void __wpadCertChallengeCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->certBusy = FALSE;

    if (status == WPAD_ERR_OK) {
        p->certWait = p->certChallenge == 0 ? 1000 : 9000;
        p->certStage = 4;
    } else if (p->certRetryCount++ != 0) {
        p->certWait = 0;
        __wpadCertFailed(chan);
    }
}

static void __wpadCertProbeReadyCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->certBusy = FALSE;

    if (status == WPAD_ERR_OK) {
        p->certWait = 0;
        p->certRetryCount++;

        if (p->certStage == 0) {
            if (p->certProbe <= 4) {
                p->certRetryCount = 0;
            }

            if (p->certProbe <= 12) {
                p->certWait = 5500;
                p->certRetryCount = 0;
            }

            if (p->certProbe == 14) {
                p->certStage = 1;
                p->certRetryCount = 0;
            }
        }

        if (p->certStage == 4 && p->certProbe == 26) {
            p->certStage = 5;
            p->certRetryCount = 0;
        }
    } else {
        p->certWait = 1000;
        p->certRetryCount += 4;
    }

    if (p->certRetryCount > 100) {
        __wpadCertFailed(chan);
    }
}

static void __wpadCertGetParamCallback(s32 chan, s32 status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u32 i;

    p->certBusy = FALSE;

    if (status == WPAD_ERR_OK) {
        for (i = 0; i < p->wmReadLength / 4; i++) {
            p->certParamPtr[i + p->certParamOffset / 4 + 1] =
                p->wmReadDataBuf[i * 4] | p->wmReadDataBuf[i * 4 + 1] << 8 |
                p->wmReadDataBuf[i * 4 + 2] << 16 |
                p->wmReadDataBuf[i * 4 + 3] << 24;
        }

        p->certRetryCount = 0;
        p->certParamOffset += p->wmReadLength;

        if (p->certParamOffset < CERT_PARAM_SIZE) {
            p->certWait = 0;
        } else {
            for (i = 0; i < CERT_PARAM_SIZE / 4; i++) {
                if (p->certParamPtr[i + 1] != 0) {
                    p->certParamPtr[0] = i + 1;
                }
            }
        }
    } else if (p->certRetryCount++ < 1) {
        p->certWait = 0;
    } else {
        __wpadCertFailed(chan);
    }
}

// Reads the next block of a number, returns TRUE when it is complete
static BOOL __wpadReadCertParam(s32 chan, u32* pParam) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (p->certParamOffset < CERT_PARAM_SIZE) {
        p->certParamPtr = pParam;
        WPADiSendReadData(&p->extCmdQueue, p->wmReadDataBuf,
                          CERT_PARAM_BLOCK_SIZE,
                          WM_REG_EXTENSION_CERT_PARAM + p->certParamOffset,
                          __wpadCertGetParamCallback);
        return FALSE;
    }

    p->certBusy = FALSE;
    p->certParamOffset = 0;
    return TRUE;
}

static void __wpadCertVerifyParamY(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADMPCertNum num;

    if (__wpadReadCertParam(chan, p->certWork)) {
        num = certn;
        num.word[1]--;

        if ((p->certWork[0] > 1 || p->certWork[1] > 1) &&
            ((p->certChallenge != 0 &&
              LINTCmp(p->certWork, certn.word) == -1) ||
             (p->certChallenge == 0 && LINTCmp(p->certWork, num.word) == -1)) &&
            LINTCmp(p->certWork, p->certParamY) == 0) {

            memset(p->certWork, 0, sizeof(p->certWork));
            p->certWork[0] = 1;
            p->certStage = 7;
            p->certWait = 0;
        } else {
            __wpadCertFailed(chan);
        }
    }
}

static void __wpadCertProbe(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    WPADiSendReadData(&p->extCmdQueue, &p->certProbe, sizeof(p->certProbe),
                      WM_REG_EXTENSION_CERT_PROBE, __wpadCertProbeReadyCallback);
}

static void __wpadCertReadParamX(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (__wpadReadCertParam(chan, p->certParamX)) {
        if ((p->certParamX[0] > 1 || p->certParamX[1] > 1) &&
            LINTCmp(p->certParamX, certn.word) == -1) {
            p->certStage = 2;
            p->certWait = 500;
        } else {
            __wpadCertFailed(chan);
        }
    }
}

static void __wpadCertCheckParamX(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (__wpadReadCertParam(chan, p->certWork)) {
        if ((p->certWork[0] > 1 || p->certWork[1] > 1) &&
            LINTCmp(p->certWork, certn.word) == -1 &&
            LINTCmp(p->certWork, p->certParamX) == 0) {

            memset(p->certWork, 0, sizeof(p->certWork));
            p->certWork[0] = 1;
            p->certChallenge = OSGetTick() & 1;
            p->certStage = 3;
            p->certWait = 0;
        } else {
            __wpadCertFailed(chan);
        }
    }
}

static void __wpadCertSendChallenge(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    WPADiSendWriteDataCmd(&p->extCmdQueue, p->certChallenge,
                          WM_REG_EXTENSION_CERT_CHALLENGE,
                          __wpadCertChallengeCallback);
}

static void __wpadCertReadParamY(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADMPCertNum num;

    if (__wpadReadCertParam(chan, p->certParamY)) {
        num = certn;
        num.word[1]--;

        if ((p->certParamY[0] > 1 || p->certParamY[1] > 1) &&
            ((p->certChallenge != 0 &&
              LINTCmp(p->certParamY, certn.word) == -1) ||
             (p->certChallenge == 0 &&
              LINTCmp(p->certParamY, num.word) == -1))) {
            p->certWait = 500;
            p->certStage = 6;
        } else {
            __wpadCertFailed(chan);
        }
    }
}

static void __wpadCertMultiplyParamX(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (p->certChallenge != 0) {
        LINTMul(p->certWork, p->certParamX, certv.word);
    } else {
        memcpy(p->certWork, p->certParamX, sizeof(p->certParamX));
    }

    p->certBusy = FALSE;
    p->certWait = 0;
    p->certStage = 8;
}

static void __wpadCertSquareParamY(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    LINTMul(p->certWork, p->certParamY, p->certParamY);

    p->certBusy = FALSE;
    p->certWait = 0;
    p->certStage = 10;
}

static void __wpadCertCompare(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    int result = LINTCmp(p->certParamX, p->certParamY);

    p->certBusy = FALSE;
    p->certWait = 0;
    p->certStage = 12;

    if (result == 0) {
        p->certResult = 1;
        p->certPassed = TRUE;
    } else {
        __wpadCertFailed(chan);
    }
}

// Certification of the MotionPlus
static void __wpadCertWork(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if (p->certResult == 0 && p->certStage >= 0 && p->wpInfo.attach) {
        if (!p->certBusy && p->certWait-- < 0) {
            p->certBusy = TRUE;

            switch (p->certStage) {
            case 0:
                __wpadCertProbe(chan);
                break;
            case 1:
                __wpadCertReadParamX(chan);
                break;
            case 2:
                __wpadCertCheckParamX(chan);
                break;
            case 3:
                __wpadCertSendChallenge(chan);
                break;
            case 4:
                __wpadCertProbe(chan);
                break;
            case 5:
                __wpadCertReadParamY(chan);
                break;
            case 6:
                __wpadCertVerifyParamY(chan);
                break;
            case 7:
                __wpadCertMultiplyParamX(chan);
                break;
            case 8:
                __wpadCertCalcModX(chan);
                break;
            case 9:
                __wpadCertSquareParamY(chan);
                break;
            case 10:
                __wpadCertCalcModY(chan);
                break;
            case 11:
                __wpadCertCompare(chan);
                break;
            }
        }

        if (p->certWorkCount++ > 60000) {
            p->certStage = 120;
            __wpadCertFailed(chan);
        }
    }
}
