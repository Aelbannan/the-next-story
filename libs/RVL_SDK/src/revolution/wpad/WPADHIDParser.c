#include <revolution/OS.h>
#include <revolution/WPAD.h>
#include <revolution/WPAD/WPADInternal.h>

#include <errno.h>
#include <math.h>
#include <string.h>

#define PI 3.141592f

#define WPAD_ACC_MIDDLE_0G 530
#define WPAD_ACC_MIDDLE_1G 636

#define MAKE_U16(hi, lo) (((u16)((hi) << 8) & 0xFF00) | ((u16)(lo) & 0xFF))
// All buttons of the Wii Remote
#define HID_BUTTON_MASK 0x9F1F

#define MAKE_BUTTON(data)                                                      \
    (MAKE_U16((data)[RPT_BTN1], (data)[RPT_BTN0]) & HID_BUTTON_MASK)

typedef void (*WPADReportHandler)(u8 chan, u8* data, WPADStatusEx* status);

static void __a1_20_status_report(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_21_user_data(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_22_ack(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_30_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_31_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_32_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_33_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_34_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_35_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_36_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_37_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_3d_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_3e_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_3f_data_type(u8 chan, u8* data, WPADStatusEx* status);
static void __a1_unused_report(u8 chan, u8* data, WPADStatusEx* status);

static void __wpadGetExtType(s32 chan, s32 result);

static WPADReportHandler __a1_input_reports_array[] = {
    __a1_20_status_report, // 0x20
    __a1_21_user_data,     // 0x21
    __a1_22_ack,           // 0x22
    __a1_unused_report,    // 0x23
    __a1_unused_report,    // 0x24
    __a1_unused_report,    // 0x25
    __a1_unused_report,    // 0x26
    __a1_unused_report,    // 0x27
    __a1_unused_report,    // 0x28
    __a1_unused_report,    // 0x29
    __a1_unused_report,    // 0x2A
    __a1_unused_report,    // 0x2B
    __a1_unused_report,    // 0x2C
    __a1_unused_report,    // 0x2D
    __a1_unused_report,    // 0x2E
    __a1_unused_report,    // 0x2F
    __a1_30_data_type,     // 0x30
    __a1_31_data_type,     // 0x31
    __a1_32_data_type,     // 0x32
    __a1_33_data_type,     // 0x33
    __a1_34_data_type,     // 0x34
    __a1_35_data_type,     // 0x35
    __a1_36_data_type,     // 0x36
    __a1_37_data_type,     // 0x37
    __a1_unused_report,    // 0x38
    __a1_unused_report,    // 0x39
    __a1_unused_report,    // 0x3A
    __a1_unused_report,    // 0x3B
    __a1_unused_report,    // 0x3C
    __a1_3d_data_type,     // 0x3D
    __a1_3e_data_type,     // 0x3E
    __a1_3f_data_type,     // 0x3F
};

static f32 _wpadCalibrationX[WPAD_MAX_CONTROLLERS];
static f32 _wpadCalibrationY[WPAD_MAX_CONTROLLERS];
static f32 _wpadCenterX[WPAD_MAX_CONTROLLERS];
static f32 _wpadCenterY[WPAD_MAX_CONTROLLERS];
static f32 _wpadRolag[WPAD_MAX_CONTROLLERS];

static u8 _wpadDevType[WPAD_MAX_CONTROLLERS];
static u8 _wpadDevMode[WPAD_MAX_CONTROLLERS];
static u8 _wpadDevType2[WPAD_MAX_CONTROLLERS]; // extension behind a MotionPlus
static u8 _wpadDevType2Sub[WPAD_MAX_CONTROLLERS];
static u8 _wpadCLCompt[WPAD_MAX_CONTROLLERS];
static u8 _wpadExtInitRetryCnt[WPAD_MAX_CONTROLLERS];

static const u8 _cExtInvalidData[21] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

static const u8 _cExtNullData[21] = {0};

void __wpadAbortInitExtension(s32 chan, s32 result);

static inline void __wpadInitExtension(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    WPADiClearQueue(&p->extCmdQueue);
    WPADiSendSetReportType(&p->extCmdQueue, p->dataFormat, p->contReport,
                           __wpadAbortInitExtension);

    p->extState = WPAD_STATE_EXT_INITIALIZED;

    if (p->UNK_0x93A) {
        WPADiSendWriteDataCmd(&p->extCmdQueue, 0, WM_REG_EXTENSION_FB,
                              __wpadAbortInitExtension);
        WPADiSendReadData(&p->extCmdQueue, p->wmReadDataBuf, 16,
                          WM_REG_EXTENSION_F0, __wpadAbortInitExtension);
    } else {
        WPADiSendWriteDataCmd(&p->extCmdQueue, 0x55, WM_REG_EXTENSION_F0,
                              __wpadAbortInitExtension);
        WPADiSendWriteDataCmd(&p->extCmdQueue, 0, WM_REG_EXTENSION_FB,
                              __wpadAbortInitExtension);
        WPADiSendReadData(&p->extCmdQueue, p->wmReadDataBuf + 10, 6,
                          WM_REG_EXTENSION_FA, __wpadAbortInitExtension);
    }

    p->UNK_0x93A = 0;
}

static inline void __wpadResetCertification(s32 chan) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->certResult = 0;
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
}

void __wpadAbortInitExtension(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8 devType;

    if (result == WPAD_ERR_OK) {
        return;
    }

    WPADiClearQueue(&p->extCmdQueue);
    p->extState = WPAD_STATE_EXT_UNINITIALIZED;

    if (result == WPAD_ERR_NO_CONTROLLER) {
        devType = WPAD_DEV_NOT_FOUND;
    } else if (p->wpInfo.attach) {
        if (_wpadExtInitRetryCnt[chan]++ < 32) {
            __wpadInitExtension(chan);
            return;
        }

        devType = WPAD_DEV_NOT_SUPPORTED;
    } else {
        WPADiSendSetReportType(&p->extCmdQueue, p->dataFormat, p->contReport,
                               NULL);
        return;
    }

    p->devType = devType;
    p->savedDevType = devType;
    p->extWasDetached = FALSE;

    if (p->extensionCB != NULL) {
        p->extensionCB(chan, devType);
    }
}

void __wpadGetDevConfig(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8* data = p->wmReadDataPtr;
    s32 sum;
    u8 i;
    s32 j;
    s32 index;
    DPDObject obj[WPAD_MAX_DPD_OBJECTS];
    s16 defX[WPAD_MAX_DPD_OBJECTS] = {127, 896, 896, 127};
    s16 defY[WPAD_MAX_DPD_OBJECTS] = {93, 93, 674, 674};
    f32 posX[WPAD_MAX_DPD_OBJECTS];
    f32 posY[WPAD_MAX_DPD_OBJECTS];
    f32 difX;
    f32 difY;
    f32 angleX;
    f32 angleY;
    f32 angle[WPAD_MAX_DPD_OBJECTS];
    f32 defAngle[WPAD_MAX_DPD_OBJECTS];

    for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
        p->devConfig.dpd[i].x = defX[i];
        p->devConfig.dpd[i].y = defY[i];
        p->devConfig.dpd[i].size = p->defaultDpdSize;
        p->devConfig.dpd[i].traceId = i;
    }

    p->devConfig.accX0g = WPAD_ACC_MIDDLE_0G;
    p->devConfig.accY0g = WPAD_ACC_MIDDLE_0G;
    p->devConfig.accZ0g = WPAD_ACC_MIDDLE_0G;
    p->devConfig.accX1g = WPAD_ACC_MIDDLE_1G;
    p->devConfig.accY1g = WPAD_ACC_MIDDLE_1G;
    p->devConfig.accZ1g = WPAD_ACC_MIDDLE_1G;
    p->devConfig.volume = 0;
    p->devConfig.motor = 0;

    if (result != WPAD_ERR_OK) {
        return;
    }

    if (p->configIndex == 0) {
        for (i = 0; i < WPAD_MAX_CONFIG_BLOCKS; i++) {
            index = i * WPAD_DPD_CONFIG_BLOCK_SIZE;
            sum = 0;

            for (j = index; j < index + WPAD_DPD_CONFIG_BLOCK_CHECKSUM; j++) {
                sum += data[j];
            }

            if ((u8)(sum + WPAD_CONFIG_BLOCK_CHECKSUM_BIAS) ==
                data[index + WPAD_DPD_CONFIG_BLOCK_CHECKSUM]) {
                obj[0].x = (s16)(data[index + 0] & 0xFF) |
                           ((data[index + 2] & 0x30) << 4);
                obj[0].y = WPAD_MAX_DPD_Y -
                           (s16)((s16)(data[index + 1] & 0xFF) |
                                 ((data[index + 2] & 0xC0) << 2));
                obj[0].size = p->defaultDpdSize;
                obj[0].traceId = 0;

                obj[1].x = (s16)(data[index + 3] & 0xFF) |
                           ((data[index + 2] & 0x03) << 8);
                obj[1].y = WPAD_MAX_DPD_Y -
                           (s16)((s16)(data[index + 4] & 0xFF) |
                                 ((data[index + 2] & 0x0C) << 6));
                obj[1].size = p->defaultDpdSize;
                obj[1].traceId = 1;

                obj[2].x = (s16)(data[index + 5] & 0xFF) |
                           ((data[index + 7] & 0x30) << 4);
                obj[2].y = WPAD_MAX_DPD_Y -
                           (s16)((s16)(data[index + 6] & 0xFF) |
                                 ((data[index + 7] & 0xC0) << 2));
                obj[2].size = p->defaultDpdSize;
                obj[2].traceId = 2;

                obj[3].x = (s16)(data[index + 8] & 0xFF) |
                           ((data[index + 7] & 0x03) << 8);
                obj[3].y = WPAD_MAX_DPD_Y -
                           (s16)((s16)(data[index + 9] & 0xFF) |
                                 ((data[index + 7] & 0x0C) << 6));
                obj[3].size = p->defaultDpdSize;
                obj[3].traceId = 3;

                for (j = 0; j < WPAD_MAX_DPD_OBJECTS; j++) {
                    if (obj[j].x < 512 && obj[j].y < 384) {
                        p->devConfig.dpd[DPD_CFG_OBJ_BL].x = obj[j].x;
                        p->devConfig.dpd[DPD_CFG_OBJ_BL].y = obj[j].y;
                        p->devConfig.dpd[DPD_CFG_OBJ_BL].size = obj[j].size;
                        p->devConfig.dpd[DPD_CFG_OBJ_BL].traceId = obj[j].traceId;
                    }
                    if (obj[j].x > 512 && obj[j].y < 384) {
                        p->devConfig.dpd[DPD_CFG_OBJ_BR].x = obj[j].x;
                        p->devConfig.dpd[DPD_CFG_OBJ_BR].y = obj[j].y;
                        p->devConfig.dpd[DPD_CFG_OBJ_BR].size = obj[j].size;
                        p->devConfig.dpd[DPD_CFG_OBJ_BR].traceId = obj[j].traceId;
                    }
                    if (obj[j].x > 512 && obj[j].y > 384) {
                        p->devConfig.dpd[DPD_CFG_OBJ_TR].x = obj[j].x;
                        p->devConfig.dpd[DPD_CFG_OBJ_TR].y = obj[j].y;
                        p->devConfig.dpd[DPD_CFG_OBJ_TR].size = obj[j].size;
                        p->devConfig.dpd[DPD_CFG_OBJ_TR].traceId = obj[j].traceId;
                    }
                    if (obj[j].x < 512 && obj[j].y > 384) {
                        p->devConfig.dpd[DPD_CFG_OBJ_TL].x = obj[j].x;
                        p->devConfig.dpd[DPD_CFG_OBJ_TL].y = obj[j].y;
                        p->devConfig.dpd[DPD_CFG_OBJ_TL].size = obj[j].size;
                        p->devConfig.dpd[DPD_CFG_OBJ_TL].traceId = obj[j].traceId;
                    }
                }
                break;
            }
        }
    }

    difX = difY = 0.0f;

    for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
        posX[i] = p->devConfig.dpd[i].x;
        posY[i] = p->devConfig.dpd[i].y;
        difX += p->devConfig.dpd[i].x - defX[i];
        difY += p->devConfig.dpd[i].y - defY[i];
    }

    difX = difX / 4.0f;
    difY = difY / 4.0f;

    angleX = (f32)atan((126.5f + difX) / 1332.5f) - (f32)atan(126.5f / 1332.5f);
    angleY = (f32)atan((93.0f + difY) / 1337.4f) - (f32)atan(93.0f / 1337.4f);

    _wpadCalibrationX[chan] = 1332.5f * (-1.0f * (f32)tan(angleX));
    _wpadCalibrationY[chan] = 1337.4f * (-1.0f * (f32)tan(angleY));

    _wpadCenterX[chan] = _wpadCenterY[chan] = 0.0f;

    for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
        posX[i] += _wpadCalibrationX[chan];
        posY[i] += _wpadCalibrationY[chan];
        _wpadCenterX[chan] += posX[i];
        _wpadCenterY[chan] += posY[i];
    }

    _wpadCenterX[chan] = _wpadCenterX[chan] / 4.0f;
    _wpadCenterY[chan] = _wpadCenterY[chan] / 4.0f;
    _wpadRolag[chan] = 0.0f;

    for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
        angle[i] = (f32)atan((posY[i] - _wpadCenterY[chan]) /
                             (posX[i] - _wpadCenterX[chan]));
        defAngle[i] = (f32)atan((defY[i] - 383.5f) / (defX[i] - 511.5f));
        _wpadRolag[chan] += angle[i] - defAngle[i];
    }

    _wpadRolag[chan] = _wpadRolag[chan] / 4.0f;

    for (i = 0; i < WPAD_MAX_CONFIG_BLOCKS; i++) {
        index = i * WPAD_DEV_CONFIG_BLOCK_SIZE;
        sum = 0;

        if (p->configIndex == 0) {
            index += WPAD_MAX_CONFIG_BLOCKS * WPAD_DPD_CONFIG_BLOCK_SIZE;
        }

        for (j = index; j < index + WPAD_DEV_CONFIG_BLOCK_CHECKSUM; j++) {
            sum += data[j];
        }

        if ((u8)(sum + WPAD_CONFIG_BLOCK_CHECKSUM_BIAS) ==
            data[index + WPAD_DEV_CONFIG_BLOCK_CHECKSUM]) {
            p->devConfig.accX0g =
                (data[index + 0] << 2) | ((data[index + 3] >> 4) & 0x03);
            p->devConfig.accY0g =
                (data[index + 1] << 2) | ((data[index + 3] >> 2) & 0x03);
            p->devConfig.accZ0g =
                (data[index + 2] << 2) | ((data[index + 3] >> 0) & 0x03);
            p->devConfig.accX1g =
                (data[index + 4] << 2) | ((data[index + 7] >> 4) & 0x03);
            p->devConfig.accY1g =
                (data[index + 5] << 2) | ((data[index + 7] >> 2) & 0x03);
            p->devConfig.accZ1g =
                (data[index + 6] << 2) | ((data[index + 7] >> 0) & 0x03);

            p->devConfig.volume = data[index + 8] & 0x7F;
            p->devConfig.motor = data[index + 8] & 0x80;
            break;
        }
    }
}

static BOOL __wpadCheckCalibration(u8* data, u8 size, BOOL crc) {
    BOOL valid = FALSE;
    u32 sum = 0;
    u32 crc32;
    u8 i;

    if (!crc) {
        for (i = 0; i < size; i++) {
            sum += data[i];
        }

        if ((u8)(sum + 0x55) == data[size] &&
            (u8)(sum + 0xAA) == data[size + 1]) {
            valid = TRUE;
        }
    } else {
        crc32 = OSCalcCRC32(data, size);

        if (crc32 == *(u32*)&data[size]) {
            valid = TRUE;
        }
    }

    return valid;
}

static inline void __wpadSetFSConfig(s32 chan, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->extConfig.u.fs.accX0g = (data[0] << 2) | ((data[3] >> 4) & 0x03);
    p->extConfig.u.fs.accY0g = (data[1] << 2) | ((data[3] >> 2) & 0x03);
    p->extConfig.u.fs.accZ0g = (data[2] << 2) | ((data[3] >> 0) & 0x03);
    p->extConfig.u.fs.accX1g = (data[4] << 2) | ((data[7] >> 4) & 0x03);
    p->extConfig.u.fs.accY1g = (data[5] << 2) | ((data[7] >> 2) & 0x03);
    p->extConfig.u.fs.accZ1g = (data[6] << 2) | ((data[7] >> 0) & 0x03);

    p->extConfig.u.fs.stickXMax = (s8)data[8];
    p->extConfig.u.fs.stickXMin = (s8)data[9];
    p->extConfig.u.fs.stickYMax = (s8)data[11];
    p->extConfig.u.fs.stickYMin = (s8)data[12];

    if (!p->calibrated) {
        p->extConfig.u.fs.stickXCenter = (s8)data[10];
        p->extConfig.u.fs.stickYCenter = (s8)data[13];
    }
}

static void __wpadGetClConfig(s32 chan, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    p->extConfig.u.cl.lStickXMax = (s8)data[0];
    p->extConfig.u.cl.lStickXMin = (s8)data[1];
    p->extConfig.u.cl.lStickYMax = (s8)data[3];
    p->extConfig.u.cl.lStickYMin = (s8)data[4];
    p->extConfig.u.cl.rStickXMax = (s8)data[6];
    p->extConfig.u.cl.rStickXMin = (s8)data[7];
    p->extConfig.u.cl.rStickYMax = (s8)data[9];
    p->extConfig.u.cl.rStickYMin = (s8)data[10];

    if (!p->calibrated) {
        p->extConfig.u.cl.lStickXCenter = (s8)data[2];
        p->extConfig.u.cl.lStickYCenter = (s8)data[5];
        p->extConfig.u.cl.rStickXCenter = (s8)data[8];
        p->extConfig.u.cl.rStickYCenter = (s8)data[11];
        p->extConfig.u.cl.triggerLZero = data[12];
        p->extConfig.u.cl.triggerRZero = data[13];
    }
}

static inline void __wpadSetDefaultFSConfig(WPADCB* p) {
    p->extConfig.u.fs.accX0g = p->extConfig.u.fs.accY0g =
        p->extConfig.u.fs.accZ0g = 512;
    p->extConfig.u.fs.accX1g = p->extConfig.u.fs.accY1g =
        p->extConfig.u.fs.accZ1g = 716;
}

static inline void __wpadSetMPConfig(s32 chan, u8* data, BOOL slow) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADMPConfig* config = slow ? &p->extConfig.mp.slow : &p->extConfig.mp.fast;

    config->pitchZero = 5000.0f + ((data[4] << 8) | data[5]) / 10.0f;
    config->yawZero = 5000.0f + ((data[0] << 8) | data[1]) / 10.0f;
    config->rollZero = 5000.0f + ((data[2] << 8) | data[3]) / 10.0f;

    config->degrees = data[12] * 6;
    if (config->degrees == 0) {
        config->degrees = 91;
    }

    config->pitchScale = ((s16)((data[10] << 8) & 0xFF00) | (s16)(data[11] & 0xFF)) / 10.0f;
    config->yawScale = ((s16)((data[6] << 8) & 0xFF00) | (s16)(data[7] & 0xFF)) / 10.0f;
    config->rollScale = ((s16)((data[8] << 8) & 0xFF00) | (s16)(data[9] & 0xFF)) / 10.0f;

    config->pitchScale = config->pitchScale < 0.0f
                             ? config->pitchScale - 4000.0f
                             : config->pitchScale + 4000.0f;
    config->yawScale = config->yawScale < 0.0f ? config->yawScale - 4000.0f
                                               : config->yawScale + 4000.0f;
    config->rollScale = config->rollScale < 0.0f ? config->rollScale - 4000.0f
                                                 : config->rollScale + 4000.0f;
}

static void __wpadGetExtConfig(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8* data = p->wmReadDataPtr;
    u8 slowSum0;
    u8 slowSum1;

    if (!p->wpInfo.attach) {
        p->devType = _wpadDevType[chan] = WPAD_DEV_CORE;
        p->devMode = _wpadDevMode[chan] = WPAD_DEV_MODE_NORMAL;
        return;
    }

    switch (result) {
    case WPAD_ERR_NO_CONTROLLER:
        p->devType = WPAD_DEV_NOT_FOUND;
        p->savedDevType = WPAD_DEV_NOT_FOUND;
        p->extWasDetached = FALSE;
        break;

    case WPAD_ERR_OK:
        p->devType = _wpadDevType[chan];
        break;

    default:
        p->devType = WPAD_DEV_NOT_SUPPORTED;
        p->savedDevType = WPAD_DEV_NOT_SUPPORTED;
        p->extWasDetached = FALSE;
        break;
    }

    p->devMode = _wpadDevMode[chan];

    if (p->devType == WPAD_DEV_FREESTYLE) {
        __wpadSetDefaultFSConfig(p);

        if (__wpadCheckCalibration(data, 14, FALSE)) {
            __wpadSetFSConfig(chan, data);
        } else if (__wpadCheckCalibration(data + 16, 14, FALSE)) {
            __wpadSetFSConfig(chan, data + 16);
        }
    } else if (p->devType == WPAD_DEV_CLASSIC) {
        if (__wpadCheckCalibration(data, 14, FALSE)) {
            __wpadGetClConfig(chan, data);
        } else {
            __wpadGetClConfig(chan, data + 16);
        }
    } else if (p->devType == WPAD_DEV_MOTION_PLUS ||
               p->devType == WPAD_DEV_MPLS_PT_FS ||
               p->devType == WPAD_DEV_MPLS_PT_CLASSIC ||
               p->devType == WPAD_DEV_MPLS_PT_UNKNOWN) {
        p->noParseMplsCount = 5;

        p->extConfig.mp.fast.pitchZero = p->extConfig.mp.fast.yawZero =
            p->extConfig.mp.fast.rollZero = 8192.0f;
        p->extConfig.mp.fast.pitchScale = p->extConfig.mp.fast.yawScale =
            p->extConfig.mp.fast.rollScale = 5333.0f;
        p->extConfig.mp.fast.degrees = 1200;

        p->extConfig.mp.slow.pitchZero = p->extConfig.mp.slow.yawZero =
            p->extConfig.mp.slow.rollZero = 8192.0f;
        p->extConfig.mp.slow.pitchScale = p->extConfig.mp.slow.yawScale =
            p->extConfig.mp.slow.rollScale = 5400.0f;
        p->extConfig.mp.slow.degrees = 270;

        p->extConfig.mp.id = 0xFFFF;
        p->extConfig.mp.crc = 0xFFFFFFFF;

        // The checksum is stored between the two blocks
        slowSum0 = data[14];
        slowSum1 = data[15];
        memcpy(data + 14, data + 16, 14);
        data[28] = slowSum0;
        data[29] = slowSum1;

        if (__wpadCheckCalibration(data, 28, TRUE)) {
            __wpadSetMPConfig(chan, data, FALSE);
            __wpadSetMPConfig(chan, data + 14, TRUE);

            p->extConfig.mp.id = (data[13] << 8) | data[27];
            p->extConfig.mp.crc = OSCalcCRC32(data, 28);
        }

        p->certStage = 0;

        if (p->lastMpId == p->extConfig.mp.id &&
            p->lastMpCrc == p->extConfig.mp.crc) {
            if (p->certPassed == TRUE) {
                p->certResult = 1;
                p->certStage = 12;
            }
        } else {
            p->certPassed = FALSE;
        }

        if (p->certPassed != TRUE && p->mpVersion >= 14) {
            p->devType = _wpadDevType[chan] = WPAD_DEV_NOT_SUPPORTED;
        }

        p->lastMpId = p->extConfig.mp.id;
        p->lastMpCrc = p->extConfig.mp.crc;
    } else if (p->devType == WPAD_DEV_BALANCE_CHECKER) {
        if (p->wmReadLength == 1) {
            return;
        }
    } else if (p->devType == WPAD_DEV_VSM) {
        if (p->wmReadLength != 32) {
            return;
        }
    }

    if (p->extensionCB != NULL) {
        p->extensionCB(chan, p->devType);
    }

    p->cmdBlkCB = NULL;
}

static void __wpadGetExtConfig2(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8* data = p->wmReadDataPtr;

    if (!p->mpExtConnected) {
        return;
    }

    if (result == WPAD_ERR_OK) {
        if (_wpadDevType2[chan] == 0) {
            __wpadSetDefaultFSConfig(p);

            if (__wpadCheckCalibration(data, 14, FALSE)) {
                __wpadSetFSConfig(chan, data);
                p->mpState = 4;
            } else if (p->mpState == 3) {
                p->mpState += 3;
            } else {
                p->mpState = 4;
            }
        } else {
            p->mpState = 4;
        }
    } else if (result == WPAD_ERR_TRANSFER) {
        p->mpState = 2;
    }
}

// Is the device type one of Nintendo's own extensions?
static BOOL __wpadIsExtEncryptMain(u8 devType) {
    if ((devType >= WPAD_DEV_FREESTYLE && devType <= WPAD_DEV_VSM) ||
        (devType >= WPAD_DEV_GUITAR && devType <= WPAD_DEV_DRUM) ||
        devType == WPAD_DEV_TURNTABLE ||
        (devType >= WPAD_DEV_BULK_1 && devType <= WPAD_DEV_BULK_8)) {
        return TRUE;
    }

    return FALSE;
}

static void __wpadGetExtType(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADCommandQueue* queue = &p->extCmdQueue;
    u8* data = p->wmReadDataBuf;

    if (result == WPAD_ERR_OK) {
        if (!p->wpInfo.attach) {
            p->devType = _wpadDevType[chan] = WPAD_DEV_CORE;
            p->devMode = _wpadDevMode[chan] = WPAD_DEV_MODE_NORMAL;
            return;
        }

        if (memcmp(data, _cExtInvalidData, 16) == 0 ||
            (data[12] == 0 && data[13] == 0)) {
            _wpadDevType[chan] = WPAD_DEV_NOT_SUPPORTED;
            _wpadDevMode[chan] = WPAD_DEV_MODE_NORMAL;
        } else {
            _wpadCLCompt[chan] = FALSE;
            _wpadDevMode[chan] = data[14];

            switch (data[15]) {
            case 0:
                _wpadDevType[chan] = WPAD_DEV_FREESTYLE;
                break;

            case 1:
                _wpadDevType[chan] = WPAD_DEV_CLASSIC;
                break;

            case 2:
                _wpadDevType[chan] =
                    WUDIsLinkedWBC() ? WPAD_DEV_BALANCE_CHECKER : WPAD_DEV_FUTURE;
                break;

            case 16:
                _wpadDevType[chan] =
                    WPADIsEnabledTRN() ? WPAD_DEV_TRAIN : WPAD_DEV_FUTURE;
                break;

            case 17:
                _wpadDevType[chan] =
                    WPADIsEnabledTKO() ? WPAD_DEV_TAIKO : WPAD_DEV_FUTURE;
                break;

            case 18:
                _wpadDevType[chan] = WPADIsEnabledWBC() ? WPAD_DEV_29 : WPAD_DEV_FUTURE;
                break;

            case 3:
                if (__OSInIPL) {
                    _wpadDevType[chan] = WPAD_DEV_CLASSIC;
                    _wpadDevMode[chan] = WPAD_DEV_MODE_CLASSIC_REDUCED;
                    _wpadCLCompt[chan] = TRUE;
                    break;
                }

                switch (data[10]) {
                case 0:
                    _wpadDevType[chan] =
                        WPADIsEnabledGTR() ? WPAD_DEV_GUITAR : WPAD_DEV_FUTURE;
                    break;

                case 1:
                    _wpadDevType[chan] =
                        WPADIsEnabledDRM() ? WPAD_DEV_DRUM : WPAD_DEV_FUTURE;
                    break;

                case 3:
                    _wpadDevType[chan] =
                        WPADIsEnabledTBL() ? WPAD_DEV_TURNTABLE : WPAD_DEV_FUTURE;
                    break;

                case 4:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_1 : WPAD_DEV_FUTURE;
                    break;

                case 5:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_2 : WPAD_DEV_FUTURE;
                    break;

                case 6:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_3 : WPAD_DEV_FUTURE;
                    break;

                case 7:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_4 : WPAD_DEV_FUTURE;
                    break;

                case 8:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_5 : WPAD_DEV_FUTURE;
                    break;

                case 9:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_6 : WPAD_DEV_FUTURE;
                    break;

                case 10:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_7 : WPAD_DEV_FUTURE;
                    break;

                case 11:
                    _wpadDevType[chan] =
                        WPADIsEnabledBLK() ? WPAD_DEV_BULK_8 : WPAD_DEV_FUTURE;
                    break;

                default:
                    _wpadDevType[chan] = WPAD_DEV_FUTURE;
                    break;
                }
                break;

            case 4:
                if (WPADIsEnabledVSM()) {
                    _wpadDevType[chan] = WPAD_DEV_VSM;
                    p->vsFirmware = 0;
                } else {
                    _wpadDevType[chan] = WPAD_DEV_FUTURE;
                }
                break;

            case 5:
            switch (data[14]) {
            case WPAD_DEV_MODE_MPLS_PT_MAIN:
            case WPAD_DEV_MODE_MPLS_PT_FS:
            case WPAD_DEV_MODE_MPLS_PT_CLASSIC:
                _wpadDevType[chan] = WPAD_DEV_MOTION_PLUS;
                break;

            default:
                _wpadDevType[chan] = WPAD_DEV_FUTURE;
                break;
            }

                p->mpExtConnected = FALSE;
                p->mpState = 0;
                p->UNK_0x93C = WPAD_DEV_NOT_FOUND;
                _wpadDevType2[chan] = data[9];
                _wpadDevType2Sub[chan] = data[8];
                p->mplsUptimeMs = 0;
                break;

            default:
                _wpadDevType[chan] = WPAD_DEV_FUTURE;
                break;
            }
        }

        if (_wpadDevType[chan] == WPAD_DEV_CLASSIC &&
            (_wpadDevMode[chan] < WPAD_DEV_MODE_CLASSIC_REDUCED ||
             _wpadDevMode[chan] > WPAD_DEV_MODE_CLASSIC_STANDARD)) {
            _wpadDevType[chan] = WPAD_DEV_NOT_SUPPORTED;
        }

        if (p->extWasDetached && p->savedDevType == _wpadDevType[chan]) {
            if (p->calibrated) {
                p->calibrated = TRUE;
            }
        } else {
            p->calibrated = FALSE;
        }

        p->savedDevType = _wpadDevType[chan];
        p->extWasDetached = FALSE;

        if (_wpadDevType[chan] == WPAD_DEV_FUTURE ||
            _wpadDevType[chan] == WPAD_DEV_NOT_SUPPORTED) {
            p->devType = _wpadDevType[chan];
            p->devMode = _wpadDevMode[chan];

            if (p->extensionCB != NULL) {
                p->extensionCB(chan, p->devType);
            }
            return;
        } else if (_wpadDevType[chan] == WPAD_DEV_MOTION_PLUS ||
                   _wpadDevType[chan] == WPAD_DEV_MPLS_PT_FS ||
                   _wpadDevType[chan] == WPAD_DEV_MPLS_PT_CLASSIC ||
                   _wpadDevType[chan] == WPAD_DEV_MPLS_PT_UNKNOWN) {
            __wpadResetCertification(chan);
            p->mpVersion = data[7];
        } else {
            if (__wpadIsExtEncryptMain(_wpadDevType[chan])) {
                p->extState = WPAD_STATE_EXT_ENCRYPTED;
                WPADiCreateKey(chan);
            } else {
                p->extState = WPAD_STATE_EXT_ENCRYPTED_3RD;
                WPADiCreateKeyFor3rd(chan);
            }

            WPADiSendWriteDataCmd(queue, 0xAA, WM_REG_EXTENSION_F0,
                                  __wpadAbortInitExtension);
            WPADiSendWriteData(queue, p->encryptionKey, 6, WM_REG_EXTENSION_40,
                               __wpadAbortInitExtension);
            WPADiSendWriteData(queue, p->encryptionKey + 6, 6,
                               WM_REG_EXTENSION_40 + 6, __wpadAbortInitExtension);
            WPADiSendWriteData(queue, p->encryptionKey + 12, 4,
                               WM_REG_EXTENSION_40 + 12, __wpadAbortInitExtension);

            if (_wpadDevType[chan] == WPAD_DEV_BALANCE_CHECKER) {
                WPADiSendWriteDataCmd(queue, 0xAA, WM_REG_EXTENSION_CERT_CHALLENGE,
                                      __wpadAbortInitExtension);
                WPADiSendWriteDataCmd(queue, 0xAA, WM_REG_EXTENSION_CERT_CHALLENGE,
                                      __wpadAbortInitExtension);
                WPADiSendWriteDataCmd(queue, 0xAA, WM_REG_EXTENSION_CERT_CHALLENGE,
                                      __wpadAbortInitExtension);
            }
        }

        WPADiSendReadData(queue, p->wmReadDataBuf, WM_EXTENSION_CONFIG_SIZE,
                          WM_REG_EXTENSION_CONFIG, p->extensionCB);
    } else {
        p->devType = WPAD_DEV_NOT_SUPPORTED;
        p->devMode = WPAD_DEV_MODE_NORMAL;
        p->savedDevType = WPAD_DEV_NOT_SUPPORTED;
        p->extWasDetached = FALSE;
    }
}

static void __wpadGetGameInfo(s32 chan, s32 result, u8 index) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8* data = p->wmReadDataPtr;
    u32 i;
    u32 sum = 0;

    if (result == WPAD_ERR_OK) {
        for (i = 0; i < offsetof(WPADGameInfo, checksum); i++) {
            sum += data[i];
        }

        if (data[offsetof(WPADGameInfo, checksum)] == (u8)(sum + 0x55)) {
            memcpy(&p->gameInfo, data, sizeof(WPADGameInfo));
            p->gameInfoErr[index] = WPAD_ERR_OK;
        } else {
            p->gameInfoErr[index] = WPAD_ERR_INVALID;
        }
    } else {
        p->gameInfoErr[index] = WPAD_ERR_INVALID;
    }
}

// Does the report carry the data format that was asked for?
static void __wpadCheckDataFormat(u8 chan, u8 reportID, WPADStatusEx* status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    if ((reportID == RPTID_DATA_BTN && p->dataFormat == WPAD_FMT_CORE_BTN) ||
        (reportID == RPTID_DATA_BTN_ACC &&
         p->dataFormat == WPAD_FMT_CORE_BTN_ACC) ||
        (reportID == RPTID_DATA_BTN_EXT8 &&
         (p->dataFormat == WPAD_FMT_FS_BTN ||
          p->dataFormat == WPAD_FMT_CLASSIC_BTN ||
          p->dataFormat == WPAD_FMT_TRAIN)) ||
        (reportID == RPTID_DATA_BTN_ACC_DPD12 &&
         p->dataFormat == WPAD_FMT_CORE_BTN_ACC_DPD) ||
        (reportID == RPTID_DATA_BTN_EXT19 &&
         p->dataFormat == WPAD_FMT_BALANCE_CHECKER) ||
        (reportID == RPTID_DATA_BTN_ACC_EXT16 &&
         (p->dataFormat == WPAD_FMT_FS_BTN_ACC ||
          p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC ||
          p->dataFormat == WPAD_FMT_VSM || p->dataFormat == WPAD_FMT_20 ||
          p->dataFormat == WPAD_FMT_BULK)) ||
        (reportID == RPTID_DATA_BTN_ACC_DPD10_EXT9 &&
         (p->dataFormat == WPAD_FMT_DRUM ||
          p->dataFormat == WPAD_FMT_MOTION_PLUS ||
          p->dataFormat == WPAD_FMT_TAIKO ||
          p->dataFormat == WPAD_FMT_TURNTABLE ||
          p->dataFormat == WPAD_FMT_FS_BTN_ACC_DPD ||
          p->dataFormat == WPAD_FMT_CLASSIC_BTN_ACC_DPD ||
          p->dataFormat == WPAD_FMT_GUITAR)) ||
        (reportID == RPTID_DATA_BTN_ACC_DPD18_1 &&
         p->dataFormat == WPAD_FMT_BTN_ACC_DPD_EXTENDED) ||
        (reportID == RPTID_DATA_BTN_ACC_DPD18_2 &&
         p->dataFormat == WPAD_FMT_BTN_ACC_DPD_EXTENDED)) {
        status->err = WPAD_ERR_OK;
    } else {
        status->err = WPAD_ERR_INVALID;
    }
}

s32 WPADiHIDParser(u8 chan, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADStatusEx* status;
    BOOL enabled;
    s32 result = WPAD_ERR_OK;

    if (data[RPT_REPORT_ID] >= RPTID_IN_LO &&
        data[RPT_REPORT_ID] <= RPTID_IN_HI) {
        enabled = OSDisableInterrupts();

        status = (WPADStatusEx*)__rvl_p_wpadcb[chan]
                     ->rxBufs[__rvl_p_wpadcb[chan]->rxBufIndex];

        if (data[RPT_REPORT_ID] != RPTID_DATA_BTN_ACC_DPD18_1 &&
            data[RPT_REPORT_ID] != RPTID_DATA_BTN_ACC_DPD18_2) {
            memset(status, 0, RX_BUFFER_SIZE);
        }

        __wpadCheckDataFormat(chan, data[RPT_REPORT_ID], status);
        __a1_input_reports_array[data[RPT_REPORT_ID] - RPTID_IN_LO](chan, data,
                                                                    status);

        if (!p->handshakeFinished) {
            status->err = WPAD_ERR_INVALID;
        }

        status->dev = p->devType;

        if (data[RPT_REPORT_ID] != RPTID_DATA_BTN_ACC_DPD18_1 &&
            data[RPT_REPORT_ID] != RPTID_DATA_BTN_ACC_DPD18_2) {
            __rvl_p_wpadcb[chan]->rxBufIndex =
                __rvl_p_wpadcb[chan]->rxBufIndex == 0;
        }

        OSRestoreInterrupts(enabled);

        WPADiExcludeButton(chan);
        WPADiCopyOut(chan);
    } else {
        result = -1;
    }

    return result;
}

static inline void __wpadCopyLastStatus(u8 chan, WPADStatusEx* status) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    memcpy(status, p->rxBufs[p->rxBufIndex == 0], RX_BUFFER_SIZE);
}

static void __a1_20_status_report(u8 chan, u8* data, WPADStatusEx* status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL attached = p->wpInfo.attach;
    BOOL enabled = OSDisableInterrupts();
    WPADExtensionCallback callback;
    u16 button;

    if (!p->handshakeFinished) {
        OSRestoreInterrupts(enabled);
        return;
    }

    p->wpInfo.attach = (data[RPT20_FLAGS] & 0x02) >> 1;
    p->wpInfo.lowBat = data[RPT20_FLAGS] & 0x01;
    p->wpInfo.led = (data[RPT20_FLAGS] & 0xF0) >> 4;
    p->wpInfo.protocol = 0;
    p->wpInfo.firmware = data[RPT20_PROTO_FW] & 0xF0;
    p->wpInfo.nearempty = (data[RPT_BTN0] & 0x80) >> 7;
    p->wpInfo.dpd = (data[RPT20_FLAGS] & 0x08) >> 3;
    p->wpInfo.speaker = (data[RPT20_FLAGS] & 0x04) >> 2;

    if (p->devType == WPAD_DEV_BALANCE_CHECKER) {
        p->wpInfo.battery = p->blcBattery;
    } else {
        if (data[RPT20_BATTERY] >= 0x55) {
            p->wpInfo.battery = 4;
        } else if (data[RPT20_BATTERY] >= 0x44) {
            p->wpInfo.battery = 3;
        } else if (data[RPT20_BATTERY] >= 0x33) {
            p->wpInfo.battery = 2;
        } else if (data[RPT20_BATTERY] >= 0x03) {
            p->wpInfo.battery = 1;
        } else {
            p->wpInfo.battery = 0;
        }
    }

    if (p->wpInfo.attach) {
        if (!attached) {
            _wpadExtInitRetryCnt[chan] = 0;
            callback = p->extensionCB;
            __wpadInitExtension(chan);
            p->devType = WPAD_DEV_UNKNOWN;
            p->devMode = WPAD_DEV_MODE_NORMAL;
            __wpadResetCertification(chan);

            if (callback != NULL) {
                callback(chan, WPAD_DEV_UNKNOWN);
            }
        }
    } else {
        p->devType = WPAD_DEV_CORE;
        p->devMode = WPAD_DEV_MODE_NORMAL;
        WPADiClearQueue(&p->extCmdQueue);
        WPADiSendSetReportType(&p->extCmdQueue, p->dataFormat, p->contReport,
                               NULL);

        if (attached) {
            p->extWasDetached = TRUE;
            p->extDetachedWait = 300;
            __wpadResetCertification(chan);

            if (p->extensionCB != NULL) {
                p->extensionCB(chan, WPAD_DEV_CORE);
            }
        }
    }

    if (p->wpInfoOut != NULL) {
        memcpy(p->wpInfoOut, &p->wpInfo, sizeof(WPADInfo));
        p->wpInfoOut = NULL;
    }

    __wpadCopyLastStatus(chan, status);

    button = data[RPT_BTN1] << 8;
    button |= data[RPT_BTN0];
    status->button = (button & HID_BUTTON_MASK) |
                     (status->button & (WPAD_BUTTON_FS_C | WPAD_BUTTON_FS_Z));

    if (status->dev != p->devType) {
        status->dev = p->devType;
        status->err = WPAD_ERR_INVALID;
    }

    if (p->cmdBlkCB != NULL && p->statusReqBusy) {
        p->cmdBlkCB(chan, WPAD_ERR_OK);
        p->cmdBlkCB = NULL;
    }

    p->statusReqBusy = FALSE;
    OSRestoreInterrupts(enabled);
}

static inline void __wpadGetMPExtType(s32 chan, s32 result) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8* data = p->wmReadDataPtr;

    if (p->mpExtConnected && p->mpState == 1) {
        if (result != WPAD_ERR_OK) {
            p->mpState = 0;
        } else {
            p->mpState = 2;
            p->calibrated = FALSE;
            _wpadDevType2[chan] = data[3];
            _wpadDevType2Sub[chan] = data[2];
        }
    }
}

static void __a1_21_user_data(u8 chan, u8* data, WPADStatusEx* status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u16 addr;
    u16 readAddr;
    u8 err = data[RPT21_SIZE_ERR] & 0x0F;
    u8 size;
    u16 readType;
    s16 offset;
    s32 result;
    u16 button;

    if (err != 0) {
        p->wmReadHadError = -1;

        if (p->cmdBlkCB != NULL) {
            if (p->extensionCB == NULL || p->extensionCB != p->cmdBlkCB) {
                p->cmdBlkCB(chan, WPAD_ERR_TRANSFER);
            }

            p->cmdBlkCB = NULL;
        }

        p->status = WPAD_ERR_OK;
    }

    size = (data[RPT21_SIZE_ERR] >> 4) + 1;
    addr = data[RPT21_ADDR0] << 8;
    addr |= data[RPT21_ADDR1];
    readAddr = p->wmReadAddress;
    readType = p->wmReadAddress >> 16;
    offset = addr - readAddr;

    if (addr >= readAddr && addr <= readAddr + p->wmReadLength) {
        if (err == 0) {
            memcpy(p->wmReadDataPtr + offset, data + RPT21_DATA, size);
        }

        if (readAddr + p->wmReadLength == addr + size) {
            if (p->wmReadHadError < 0) {
                result = WPAD_ERR_TRANSFER;
            } else {
                result = WPAD_ERR_OK;
            }

            if (readType == (WM_REG_EXTENSION_CONFIG >> 16) &&
                (p->extState == WPAD_STATE_EXT_ENCRYPTED ||
                 p->extState == WPAD_STATE_EXT_ENCRYPTED_3RD)) {
                WPADiDecode(chan, p->wmReadDataPtr, p->wmReadLength, readAddr);
            }

            if ((p->wmReadAddress == WM_ADDR_MEM_DEV_CONFIG_0 &&
                 p->configIndex == 0) ||
                (p->wmReadAddress == WM_ADDR_MEM_176C && p->configIndex == 1)) {
                __wpadGetDevConfig(chan, result);
            }

            if (p->wmReadAddress == WM_REG_EXTENSION_CONFIG) {
                __wpadGetExtConfig(chan, result);
            }

            if (p->wmReadAddress == WM_REG_EXTENSION_F0 ||
                p->wmReadAddress == WM_REG_EXTENSION_FA) {
                __wpadGetExtType(chan, result);
            }

            if (p->wmReadAddress == WM_REG_EXTENSION_EXT_TYPE_2) {
                __wpadGetMPExtType(chan, result);
            }

            if (p->wmReadAddress == WM_REG_EXTENSION_40) {
                __wpadGetExtConfig2(chan, result);
            }

            if (p->wmReadAddress == WM_REG_EXTENSION_F3) {
                if (p->parseMPBuf == 3) {
                    p->mpState = 9;
                } else if (p->parseMPBuf == 4) {
                    p->mpState = 6;
                }
            }

            if (p->wmReadAddress == WM_ADDR_MEM_GAME_INFO_0) {
                __wpadGetGameInfo(chan, result, 0);
            }

            if (p->wmReadAddress == WM_ADDR_MEM_GAME_INFO_1) {
                __wpadGetGameInfo(chan, result, 1);
            }

            if (p->cmdBlkCB != NULL) {
                p->cmdBlkCB(chan, result);
                p->cmdBlkCB = NULL;
            }

            p->status = WPAD_ERR_OK;
        }
    }

    __wpadCopyLastStatus(chan, status);

    button = data[RPT_BTN1] << 8;
    button |= data[RPT_BTN0];
    status->button = (button & HID_BUTTON_MASK) |
                     (status->button & (WPAD_BUTTON_FS_C | WPAD_BUTTON_FS_Z));

    if (status->dev != p->devType) {
        status->dev = p->devType;
        status->err = WPAD_ERR_INVALID;
    }

    OSRestoreInterrupts(enabled);
}

static void __a1_22_ack(u8 chan, u8* data, WPADStatusEx* status) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 result;
    u8 reportID;
    u16 button;

    __wpadCopyLastStatus(chan, status);

    button = data[RPT_BTN1] << 8;
    button |= data[RPT_BTN0];
    status->button = (button & HID_BUTTON_MASK) |
                     (status->button & (WPAD_BUTTON_FS_C | WPAD_BUTTON_FS_Z));

    if (status->dev != p->devType) {
        status->dev = p->devType;
        status->err = WPAD_ERR_INVALID;
    }

    reportID = data[RPT22_ACKED_RPT_ID];

    if (data[RPT22_ERR_CODE] == 0) {
        result = WPAD_ERR_OK;
    } else {
        result = WPAD_ERR_TRANSFER;
    }

    if (p->lastReportID == reportID) {
        if (p->cmdBlkCB != NULL) {
            p->cmdBlkCB(chan, result);
            p->cmdBlkCB = NULL;
        }

        p->status = WPAD_ERR_OK;
    }

    OSRestoreInterrupts(enabled);
}

static void __parse_dpd_data(s32 chan, WPADStatusEx** status, u8 fmt, u8* data,
                             int size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    u8 i;
    u8 x;
    u8 y;
    u8 xy;
    f32 dx;
    f32 dy;

    if (p->dpdBusy) {
        (*status)->err = WPAD_ERR_INVALID;
        return;
    }

    if (fmt == WPAD_DPD_STANDARD) {
        for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
            if (i * 3 + 2 < size) {
                x = data[i * 3 + 0];
                y = data[i * 3 + 1];
                xy = data[i * 3 + 2];

                (*status)->obj[i].x = (s16)(x & 0xFF) | ((xy & 0x30) << 4);
                (*status)->obj[i].y =
                    WPAD_MAX_DPD_Y - (s16)((s16)(y & 0xFF) | ((xy & 0xC0) << 2));
                (*status)->obj[i].size = xy & 0x0F;
                (*status)->obj[i].size =
                    (u8)(PI * ((f32)(*status)->obj[i].size *
                               (f32)(*status)->obj[i].size));

                if ((*status)->obj[i].size == 0 ||
                    (*status)->obj[i].x == WPAD_MAX_DPD_X ||
                    (*status)->obj[i].y == WPAD_MAX_DPD_Y) {
                    (*status)->obj[i].x = 0;
                    (*status)->obj[i].y = WPAD_MAX_DPD_Y;
                    (*status)->obj[i].size = 0;
                }

                (*status)->obj[i].traceId = i;
            } else {
                (*status)->obj[i].x = 0;
                (*status)->obj[i].y = WPAD_MAX_DPD_Y;
                (*status)->obj[i].size = 0;
                (*status)->obj[i].traceId = i;
            }
        }
    } else if (fmt == WPAD_DPD_BASIC) {
        for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
            x = *(data + i * 3 - i / 2);
            y = *(data + i * 3 - i / 2 + 1);
            xy = data[i / 2 * 5 + 2];

            if (i % 2 == 0) {
                (*status)->obj[i].x = (s16)(x & 0xFF) | ((xy & 0x30) << 4);
                (*status)->obj[i].y =
                    WPAD_MAX_DPD_Y - (s16)((s16)(y & 0xFF) | ((xy & 0xC0) << 2));
            } else {
                (*status)->obj[i].x = (s16)(x & 0xFF) | ((xy & 0x03) << 8);
                (*status)->obj[i].y =
                    WPAD_MAX_DPD_Y - (s16)((s16)(y & 0xFF) | ((xy & 0x0C) << 6));
            }

            if ((*status)->obj[i].x == WPAD_MAX_DPD_X ||
                (*status)->obj[i].y == WPAD_MAX_DPD_Y) {
                (*status)->obj[i].x = 0;
                (*status)->obj[i].y = WPAD_MAX_DPD_Y;
                (*status)->obj[i].size = 0;
            } else {
                (*status)->obj[i].size = 12;
            }

            (*status)->obj[i].traceId = i;
        }
    }

    for (i = 0; i < WPAD_MAX_DPD_OBJECTS; i++) {
        if ((*status)->obj[i].x != 0 || (*status)->obj[i].y != WPAD_MAX_DPD_Y) {
            dx = (*status)->obj[i].x + _wpadCalibrationX[chan] -
                 _wpadCenterX[chan];
            dy = (*status)->obj[i].y + _wpadCalibrationY[chan] -
                 _wpadCenterY[chan];

            (*status)->obj[i].x =
                _wpadCenterX[chan] + (dx * (f32)cos(-1.0f * _wpadRolag[chan]) -
                                      dy * (f32)sin(-1.0f * _wpadRolag[chan]));
            (*status)->obj[i].y =
                _wpadCenterY[chan] + (dx * (f32)sin(-1.0f * _wpadRolag[chan]) +
                                      dy * (f32)cos(-1.0f * _wpadRolag[chan]));
        }
    }
}

static void __parse_dpdex_data(s32 chan, WPADStatusEx** status, u8 index,
                               u8* data, int size) {
    (*status)->obj[index].x = (s16)(data[0] & 0xFF) | ((data[2] & 0x30) << 4);
    (*status)->obj[index].y =
        WPAD_MAX_DPD_Y - (s16)((s16)(data[1] & 0xFF) | ((data[2] & 0xC0) << 2));
    (*status)->exp[index].pixel = (((s16)((data[7] << 8) & 0xFF00) | data[8]) & 0x3FF) << 6;
    (*status)->exp[index].radius = data[2] & 0x0F;

    (*status)->exp[index].range_x1 = (s8)data[3] == -1 ? 0 : data[3];
    (*status)->exp[index].range_y1 = (s8)data[4] == -1 ? 0 : data[4];
    (*status)->exp[index].range_x2 = (s8)data[5] == -1 ? 0 : data[5];
    (*status)->exp[index].range_y2 = (s8)data[6] == -1 ? 0 : data[6];

    (*status)->exp[index].range_x1 = (*status)->exp[index].range_x1 << 3;
    (*status)->exp[index].range_y1 =
        WPAD_MAX_DPD_Y - (s16)((*status)->exp[index].range_y1 << 3);
    (*status)->exp[index].range_x2 = (*status)->exp[index].range_x2 << 3;
    (*status)->exp[index].range_y2 =
        WPAD_MAX_DPD_Y - (s16)((*status)->exp[index].range_y2 << 3);

    (*status)->obj[index].size = PI * ((f32)(*status)->exp[index].radius *
                                       (f32)(*status)->exp[index].radius);

    if ((*status)->obj[index].size == 0 ||
        (*status)->obj[index].x == WPAD_MAX_DPD_X ||
        (*status)->obj[index].y == WPAD_MAX_DPD_Y ||
        (*status)->exp[index].radius == 15) {
        (*status)->obj[index].x = 0;
        (*status)->obj[index].y = WPAD_MAX_DPD_Y;
        (*status)->obj[index].size = 0;
        (*status)->exp[index].pixel = 0;
        (*status)->exp[index].radius = 0;
    }

    (*status)->obj[index].traceId = index;
}

static inline s16 __wpadClamp(s16 value, s16 min, s16 max) {
    s16 result = value;

    if (value < min) {
        result = min;
    }

    if (value > max) {
        result = max;
    }

    return result;
}

static void __parse_cl_data(s32 chan, WPADStatusEx** status, s32 devMode,
                            u8* data, u32 size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADCLStatus** cl = (WPADCLStatus**)status;

    switch (devMode) {
    case WPAD_DEV_MODE_CLASSIC_EXTENDED:
        (*cl)->clLStickX = (s16)((s16)(data[0] << 2) & (s16)0xFFFC) |
                           ((s16)(data[4] >> 0) & 0x03);
        (*cl)->clRStickX = (s16)((s16)(data[1] << 2) & (s16)0xFFFC) |
                           ((s16)(data[4] >> 2) & 0x03);
        (*cl)->clLStickY = (s16)((s16)(data[2] << 2) & (s16)0xFFFC) |
                           ((s16)(data[4] >> 4) & 0x03);
        (*cl)->clRStickY = (s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                           (s16)(data[4] >> 6);
        (*cl)->clTriggerL = data[5];
        (*cl)->clTriggerR = size < 9 ? 0 : data[6];
        (*cl)->clButton = size < 9 ? 0 : MAKE_U16(data[7], data[8]) ^ 0xFFFF;
        break;

    case WPAD_DEV_MODE_CLASSIC_STANDARD:
        (*cl)->clLStickX = (s16)(data[0] & 0xFF) << 2;
        (*cl)->clRStickX = (s16)(data[1] & 0xFF) << 2;
        (*cl)->clLStickY = (s16)(data[2] & 0xFF) << 2;
        (*cl)->clRStickY = (s16)(data[3] & 0xFF) << 2;
        (*cl)->clTriggerL = data[4];
        (*cl)->clTriggerR = data[5];
        (*cl)->clButton = size < 8 ? 0 : MAKE_U16(data[6], data[7]) ^ 0xFFFF;
        break;

    case WPAD_DEV_MODE_CLASSIC_REDUCED:
    default:
        (*cl)->clLStickX = (data[0] & 0x3F) << 4;
        (*cl)->clLStickY = (data[1] & 0x3F) << 4;
        (*cl)->clRStickX =
            (s16)((s16)(data[2] >> 7) | ((s16)((s16)(data[0] >> 3) & 0x18) | (s16)((s16)(data[1] >> 5) & 0x06)))
            << 5;
        (*cl)->clRStickY = (data[2] & 0x1F) << 5;
        (*cl)->clTriggerL =
            (u8)(((u8)(data[2] >> 2) & 0x18) | (u8)(data[3] >> 5)) << 3;
        (*cl)->clTriggerR = (data[3] & 0x1F) << 3;
        (*cl)->clButton = MAKE_U16(data[4], data[5]) ^ 0xFFFF;
        break;
    }

    if (p->devType == WPAD_DEV_CLASSIC) {
        (*cl)->clLStickX -= 512;
        (*cl)->clLStickY -= 512;
        (*cl)->clRStickX -= 512;
        (*cl)->clRStickY -= 512;
    } else if (p->devType != WPAD_DEV_TAIKO) {
        (*cl)->clLStickX -= 512;
        (*cl)->clLStickY -= 512;
    }

    if (!p->calibrated) {
        p->calibrated = TRUE;

        if (p->devType != WPAD_DEV_TAIKO) {
            p->extConfig.u.cl.lStickXCenter = (*cl)->clLStickX;
            p->extConfig.u.cl.lStickYCenter = (*cl)->clLStickY;
        } else {
            p->extConfig.u.cl.lStickXCenter = 0;
            p->extConfig.u.cl.lStickYCenter = 0;
        }

        if (p->devType == WPAD_DEV_CLASSIC) {
            p->extConfig.u.cl.rStickXCenter = (*cl)->clRStickX;
            p->extConfig.u.cl.rStickYCenter = (*cl)->clRStickY;
            p->extConfig.u.cl.triggerLZero = (*cl)->clTriggerL;
            p->extConfig.u.cl.triggerRZero = (*cl)->clTriggerR;
        } else {
            p->extConfig.u.cl.rStickXCenter = 0;
            p->extConfig.u.cl.rStickYCenter = 0;
            p->extConfig.u.cl.triggerLZero = 0;
            p->extConfig.u.cl.triggerRZero = 0;
        }
    }

    if (p->devType != WPAD_DEV_TAIKO) {
        (*cl)->clLStickX = __wpadClamp(
            (*cl)->clLStickX - p->extConfig.u.cl.lStickXCenter, -512, 511);
        (*cl)->clLStickY = __wpadClamp(
            (*cl)->clLStickY - p->extConfig.u.cl.lStickYCenter, -512, 511);
    } else {
        (*cl)->clLStickX = __wpadClamp(
            (*cl)->clLStickX - p->extConfig.u.cl.lStickXCenter, 0, 1024);
        (*cl)->clLStickY = __wpadClamp(
            (*cl)->clLStickY - p->extConfig.u.cl.lStickYCenter, 0, 1024);
    }

    if (p->devType == WPAD_DEV_CLASSIC) {
        (*cl)->clRStickX = __wpadClamp(
            (*cl)->clRStickX - p->extConfig.u.cl.rStickXCenter, -512, 511);
        (*cl)->clRStickY = __wpadClamp(
            (*cl)->clRStickY - p->extConfig.u.cl.rStickYCenter, -512, 511);

        if ((*cl)->clTriggerL > 72) {
            (*cl)->clButton |= WPAD_BUTTON_CL_L;
        }
        if ((*cl)->clTriggerR > 72) {
            (*cl)->clButton |= WPAD_BUTTON_CL_R;
        }

        (*cl)->clTriggerL = 0;
        (*cl)->clTriggerR = 0;
    }

    if (_wpadCLCompt[chan]) {
        (*cl)->clRStickX = 0;
        (*cl)->clRStickY = 0;
        (*cl)->clTriggerL = 0;
        (*cl)->clTriggerR = 0;
    }
}

// Balance Board
static void __parse_bl_data(s32 chan, WPADStatusEx** status, s32 devMode, u8* data,
                        u32 size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADBLStatus** bl = (WPADBLStatus**)status;
    int voltage;

    (*bl)->press[0] = MAKE_U16(data[0], data[1]);
    (*bl)->press[1] = MAKE_U16(data[2], data[3]);
    (*bl)->press[2] = MAKE_U16(data[4], data[5]);
    (*bl)->press[3] = MAKE_U16(data[6], data[7]);
    (*bl)->temp = data[8];
    (*bl)->battery = data[10];

    voltage = (*bl)->battery * 2;

    if (voltage >= 260) {
        p->blcBattery = 4;
    } else if (voltage >= 250 && voltage < 260) {
        p->blcBattery = 3;
    } else if (voltage >= 240 && voltage < 250) {
        p->blcBattery = 2;
    } else if (voltage >= 212 && voltage < 240) {
        p->blcBattery = 1;
    } else {
        p->blcBattery = 0;
    }

    if (!p->calibrated) {
        p->calibrated = TRUE;
    }
}

static void __parse_vs_data(s32 chan, WPADStatusEx** status, u8 format,
                            u8* data, u32 size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADVSStatus** vs = (WPADVSStatus**)status;

    (*vs)->at_0x40 = data[0];
    (*vs)->at_0x36[0] = ((u16)(data[1] << 2) & 0x3FC) | ((u16)(data[6] >> 6) & 0x03);
    (*vs)->at_0x36[1] = ((u16)(data[2] << 2) & 0xFFFC) | ((u16)(data[6] >> 4) & 0x03);
    (*vs)->at_0x36[2] = ((u16)(data[3] << 2) & 0xFFFC) | ((u16)(data[6] >> 2) & 0x03);
    (*vs)->at_0x36[3] = ((u16)(data[4] << 2) & 0xFFFC) | ((u16)(data[6] >> 0) & 0x03);
    (*vs)->at_0x36[4] = ((u16)(data[5] << 2) & 0x3FC) | ((u16)(data[7] >> 6) & 0x03);
    (*vs)->at_0x34 = data[8];
    (*vs)->at_0x2a[0] = ((u16)(data[9] << 2) & 0x3FC) | ((u16)(data[14] >> 6) & 0x03);
    (*vs)->at_0x2a[1] = ((u16)(data[10] << 2) & 0xFFFC) | ((u16)(data[14] >> 4) & 0x03);
    (*vs)->at_0x2a[2] = ((u16)(data[11] << 2) & 0xFFFC) | ((u16)(data[14] >> 2) & 0x03);
    (*vs)->at_0x2a[3] = ((u16)(data[12] << 2) & 0xFFFC) | ((u16)(data[14] >> 0) & 0x03);
    (*vs)->at_0x2a[4] = ((u16)(data[13] << 2) & 0x3FC) | ((u16)(data[15] >> 6) & 0x03);
    (*vs)->at_0x42 = ((u16)(data[7] << 4) & 0xF3F0) | ((u16)(data[15] >> 2) & 0x0F);

    if (p->vsFirmware < 8) {
        (*vs)->at_0x44 = 0xFF;
    } else {
        (*vs)->at_0x44 = data[15] & 0x03;
    }
}

// MotionPlus, with or without an extension plugged into it
static void __parse_mp_data(s32 chan, WPADStatusEx** status, u32 devMode, u8* data,
                        u32 size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADMPStatus** mp = (WPADMPStatus**)status;
    WPADMPStatus* last;
    s16 stickX;
    s16 stickY;
    u8 connected;
    u8 index;

    if (p->noParseMplsCount != 0) {
        p->noParseMplsCount--;
        (*mp)->err = WPAD_ERR_INVALID;
    }

    if ((*mp)->err != WPAD_ERR_OK) {
        return;
    }

    if (devMode == WPAD_DEV_MODE_MPLS_PT_MAIN) {
        if ((data[5] & 0x03) == 2) {
            (*mp)->stat = (u8)(((data[3] & 0x03) << 2) | (data[4] & 0x03)) |
                          WPAD_MPLS_STATUS_DATA_VALID;
            (*mp)->pitch = (s16)(data[2] & 0xFF) | ((data[5] & 0xFC) << 6);
            (*mp)->yaw = (s16)(data[0] & 0xFF) | ((data[3] & 0xFC) << 6);
            (*mp)->roll = (s16)(data[1] & 0xFF) | ((data[4] & 0xFC) << 6);
        } else {
            (*mp)->err = WPAD_ERR_CORRUPTED;
        }
    } else if (devMode == WPAD_DEV_MODE_MPLS_PT_FS ||
               devMode == WPAD_DEV_MODE_MPLS_PT_CLASSIC) {
        index = p->rxBufIndex == 0;
        last = (WPADMPStatus*)p->rxBufs[index];

        if (data[5] & 0x01) {
            (*mp)->stat = 0;
            (*mp)->err = WPAD_ERR_CORRUPTED;
        } else if (!(data[5] & 0x02)) {
            // Data of the extension: the gyro values stay as they were
            (*mp)->pitch = last->pitch;
            (*mp)->yaw = last->yaw;
            (*mp)->roll = last->roll;
            (*mp)->stat = last->stat;

            if ((data[0] == 0xFF && data[1] == 0xFF) || p->mpState != 5 ||
                (p->devType == WPAD_DEV_MPLS_PT_FS &&
                 p->devMode != WPAD_DEV_MODE_MPLS_PT_FS) ||
                (p->devType == WPAD_DEV_MPLS_PT_CLASSIC &&
                 p->devMode != WPAD_DEV_MODE_MPLS_PT_CLASSIC) ||
                p->devType == WPAD_DEV_MPLS_PT_UNKNOWN) {
                (*mp)->stat &= 0xBF; // all but WPAD_MPLS_STATUS_EXTENSION_DATA_VALID; a number as in github.com/Swiftshine/key
            } else {
                (*mp)->stat |=
                    (data[4] & 0x01) | WPAD_MPLS_STATUS_EXTENSION_DATA_VALID;

                if (p->devType == WPAD_DEV_MPLS_PT_FS) {
                    (*mp)->ext.fs.fsStickX = data[0];
                    (*mp)->ext.fs.fsStickY = data[1];
                    (*mp)->ext.fs.fsAccX =
                        (s16)((s16)((s16)(data[2] << 2) & (s16)0xFFFC) |
                              (s16)((data[5] >> 3) & 0x02)) -
                        p->extConfig.u.fs.accX0g;
                    (*mp)->ext.fs.fsAccY =
                        (s16)((s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                              (s16)((data[5] >> 4) & 0x02)) -
                        p->extConfig.u.fs.accY0g;
                    (*mp)->ext.fs.fsAccZ =
                        (s16)((s16)((s16)(data[4] << 2) & (s16)0xFFF8) |
                              ((data[5] >> 5) & 0x06)) -
                        p->extConfig.u.fs.accZ0g;
                    (*mp)->button |= (~data[5] & 0x0C) << 11;

                    if (!p->calibrated) {
                        p->calibrated = TRUE;
                        p->extConfig.u.fs.stickXCenter =
                            (*mp)->ext.fs.fsStickX;
                        p->extConfig.u.fs.stickYCenter =
                            (*mp)->ext.fs.fsStickY;
                    }

                    stickX = (u8)(*mp)->ext.fs.fsStickX -
                             (u8)p->extConfig.u.fs.stickXCenter;
                    stickY = (u8)(*mp)->ext.fs.fsStickY -
                             (u8)p->extConfig.u.fs.stickYCenter;

                    if (stickX < -128) {
                        (*mp)->ext.fs.fsStickX = -128;
                    } else if (stickX > 127) {
                        (*mp)->ext.fs.fsStickX = 127;
                    } else {
                        (*mp)->ext.fs.fsStickX = stickX;
                    }

                    if (stickY < -128) {
                        (*mp)->ext.fs.fsStickY = -128;
                    } else if (stickY > 127) {
                        (*mp)->ext.fs.fsStickY = 127;
                    } else {
                        (*mp)->ext.fs.fsStickY = stickY;
                    }
                } else if (p->devType == WPAD_DEV_MPLS_PT_CLASSIC) {
                    (*mp)->ext.cl.clLStickX = (data[0] & 0x3E) << 4;
                    (*mp)->ext.cl.clLStickY = (data[1] & 0x3E) << 4;
                    (*mp)->ext.cl.clRStickX =
                        (s16)((s16)(data[2] >> 7) | ((s16)((s16)(data[0] >> 3) & 0x18) | (s16)((s16)(data[1] >> 5) & 0x06)))
            << 5;
                    (*mp)->ext.cl.clRStickY = (data[2] & 0x1F) << 5;
                    (*mp)->ext.cl.clTriggerL =
                        (u8)(((u8)(data[2] >> 2) & 0x18) | (u8)(data[3] >> 5))
                        << 3;
                    (*mp)->ext.cl.clTriggerR = (data[3] & 0x1F) << 3;
                    (*mp)->ext.cl.clButton =
                        (((data[0] & 0x01) | ((data[1] & 0x01) << 1)) |
                         (((data[4] << 8) & 0xFE00) | (data[5] & 0xFC))) ^
                        0xFEFF;

                    (*mp)->ext.cl.clLStickX -= 512;
                    (*mp)->ext.cl.clLStickY -= 512;
                    (*mp)->ext.cl.clRStickX -= 512;
                    (*mp)->ext.cl.clRStickY -= 512;

                    if (!p->calibrated) {
                        p->calibrated = TRUE;
                        p->extConfig.u.cl.lStickXCenter =
                            (*mp)->ext.cl.clLStickX;
                        p->extConfig.u.cl.lStickYCenter =
                            (*mp)->ext.cl.clLStickY;
                        p->extConfig.u.cl.rStickXCenter =
                            (*mp)->ext.cl.clRStickX;
                        p->extConfig.u.cl.rStickYCenter =
                            (*mp)->ext.cl.clRStickY;
                        p->extConfig.u.cl.triggerLZero =
                            (*mp)->ext.cl.clTriggerL;
                        p->extConfig.u.cl.triggerRZero =
                            (*mp)->ext.cl.clTriggerR;
                    }

                    (*mp)->ext.cl.clLStickX =
                        __wpadClamp((*mp)->ext.cl.clLStickX -
                                        p->extConfig.u.cl.lStickXCenter,
                                    -512, 511);
                    (*mp)->ext.cl.clLStickY =
                        __wpadClamp((*mp)->ext.cl.clLStickY -
                                        p->extConfig.u.cl.lStickYCenter,
                                    -512, 511);
                    (*mp)->ext.cl.clRStickX =
                        __wpadClamp((*mp)->ext.cl.clRStickX -
                                        p->extConfig.u.cl.rStickXCenter,
                                    -512, 511);
                    (*mp)->ext.cl.clRStickY =
                        __wpadClamp((*mp)->ext.cl.clRStickY -
                                        p->extConfig.u.cl.rStickYCenter,
                                    -512, 511);

                    if ((*mp)->ext.cl.clTriggerL > 72) {
                        (*mp)->ext.cl.clButton |= WPAD_BUTTON_CL_L;
                    }
                    if ((*mp)->ext.cl.clTriggerR > 72) {
                        (*mp)->ext.cl.clButton |= WPAD_BUTTON_CL_R;
                    }

                    (*mp)->ext.cl.clTriggerL = 0;
                    (*mp)->ext.cl.clTriggerR = 0;
                }
            }
        } else {
            // Data of the gyros: the extension stays as it was
            (*mp)->ext = last->ext;
            (*mp)->button |=
                last->button & (WPAD_BUTTON_FS_C | WPAD_BUTTON_FS_Z);
            (*mp)->stat = (u8)(((data[3] & 0x03) << 2) | (data[4] & 0x03)) |
                          WPAD_MPLS_STATUS_DATA_VALID;

            if ((*mp)->stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED) {
                (*mp)->stat |=
                    last->stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID;
            }

            (*mp)->pitch = (s16)(data[2] & 0xFF) | ((data[5] & 0xFC) << 6);
            (*mp)->yaw = (s16)(data[0] & 0xFF) | ((data[3] & 0xFC) << 6);
            (*mp)->roll = (s16)(data[1] & 0xFF) | ((data[4] & 0xFC) << 6);
        }
    } else {
        (*mp)->err = WPAD_ERR_CORRUPTED;
    }

    if ((*mp)->err != WPAD_ERR_OK) {
        return;
    }

    connected = p->mpExtConnected;

    if (!((*mp)->stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {
        if (p->mpState != 5) {
            connected = FALSE;
        }

        p->mpExtConnected = FALSE;
        p->mpState = 0;
        p->devType = WPAD_DEV_MOTION_PLUS;
        (*mp)->stat &= 0xBE; // all but WPAD_MPLS_STATUS_EXTENSION_DATA_VALID and WPAD_MPLS_STATUS_EXTENSION_CONNECTED

        if (connected && p->extensionCB != NULL) {
            p->extensionCB(chan, p->devType);
        }
    } else if (!connected && p->mpState == 0) {
        if (WPADiSendReadData(&p->extCmdQueue, p->wmReadDataBuf, 4,
                              WM_REG_EXTENSION_EXT_TYPE_2, NULL)) {
            p->mpExtConnected = TRUE;
            p->mpState = 1;
        }
    }

    if (p->mpState == 2 || p->mpState == 9) {
        if (WPADiSendReadData(&p->extCmdQueue, p->wmReadDataBuf, 16,
                              WM_REG_EXTENSION_40, NULL)) {
            p->mpState++;
        }
    } else if (p->mpState == 4) {
        p->mpState = 5;

        switch (_wpadDevType2[chan]) {
        case 0:
            p->devType = WPAD_DEV_MPLS_PT_FS;
            break;

        case 1:
            p->devType = WPAD_DEV_MPLS_PT_CLASSIC;
            break;

        case 3:
            if (__OSInIPL) {
                p->devType = WPAD_DEV_MPLS_PT_CLASSIC;
            } else {
                p->devType = WPAD_DEV_MPLS_PT_UNKNOWN;
            }
            break;

        default:
            p->devType = WPAD_DEV_MPLS_PT_UNKNOWN;
            break;
        }

        if (p->extensionCB != NULL) {
            p->extensionCB(chan, p->devType);
        }
    } else if (p->mpState == 6) {
        if (WPADiIsAvailableCmdQueue(&p->extCmdQueue, 2)) {
            WPADiSendWriteDataCmd(&p->extCmdQueue, 1, WM_REG_EXTENSION_F3,
                                  NULL);
            WPADiSendReadData(&p->extCmdQueue, &p->parseMPBuf, 1,
                              WM_REG_EXTENSION_F3, NULL);
            p->mpState = 7;
        }
    }
}

static inline void __parse_fs_data(s32 chan, WPADStatusEx** status, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADFSStatus** fs = (WPADFSStatus**)status;

    (*fs)->fsStickX = data[0];
    (*fs)->fsStickY = data[1];
    (*fs)->fsAccX = (s16)((s16)((s16)(data[2] << 2) & (s16)0xFFFC) |
                          ((s16)(data[5] >> 2) & 0x03)) -
                    p->extConfig.u.fs.accX0g;
    (*fs)->fsAccY = (s16)((s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                          ((s16)(data[5] >> 4) & 0x03)) -
                    p->extConfig.u.fs.accY0g;
    (*fs)->fsAccZ = (s16)((s16)((s16)(data[4] << 2) & (s16)0xFFFC) |
                          (s16)(data[5] >> 6)) -
                    p->extConfig.u.fs.accZ0g;
    (*fs)->button |= (~data[5] & 0x03) << 13;

    if (!p->calibrated) {
        p->calibrated = TRUE;
        p->extConfig.u.fs.stickXCenter = (*fs)->fsStickX;
        p->extConfig.u.fs.stickYCenter = (*fs)->fsStickY;
    }

    (*fs)->fsStickX = __wpadClamp(
        (u8)(*fs)->fsStickX - (u8)p->extConfig.u.fs.stickXCenter, -128, 127);
    (*fs)->fsStickY = __wpadClamp(
        (u8)(*fs)->fsStickY - (u8)p->extConfig.u.fs.stickYCenter, -128, 127);
}

static inline void __parse_bk_data(WPADStatusEx** status, u8* data, int size) {
    WPADBKStatus** bk = (WPADBKStatus**)status;
    u16 i;

    for (i = 0; i < size; i++) {
        (*bk)->bulk[i] = data[i];
    }
}

static inline void __parse_tr_data(WPADStatusEx** status, u8* data) {
    WPADTRStatus** tr = (WPADTRStatus**)status;

    (*tr)->brake = data[2];
    (*tr)->mascon = data[3];
    (*tr)->trButton = MAKE_U16(data[6], data[7]) ^ 0xFFFF;
}

static inline void __parse_29_data(WPADStatusEx** status, u8* data) {
    WPAD29Status** st = (WPAD29Status**)status;

    (*st)->at_0x2a = ((data[2] & 0x0F) << 8) | (s16)(data[0] & 0xFF);
    (*st)->at_0x2c = ((data[2] & 0xF0) << 4) | (s16)(data[1] & 0xFF);
    (*st)->at_0x2e = ((data[5] & 0x0C) << 6) | (s16)(data[3] & 0xFF);
    (*st)->button |= (~data[5] & 0x03) << 13;
}

static void __wpadParseExt(s32 chan, WPADStatusEx* status, u8 devMode, u8* data,
                           u8 size) {
    WPADCB* p = __rvl_p_wpadcb[chan];
    WPADStatusEx* st = status;
    s8 err;

    if (p->lastExtErr == WPAD_ERR_NO_CONTROLLER) {
        p->lastExtErr = st->err;
        p->lastExtDevType = p->devType;
        p->lastExtSize = size;
        memcpy(p->lastExtData, data, size);
    }

    if (st->err == WPAD_ERR_OK) {
        if (memcmp(data, _cExtNullData, size) == 0) {
            st->err = WPAD_ERR_INVALID;
        } else if (memcmp(data, _cExtInvalidData, size) == 0) {
            st->err = WPAD_ERR_CORRUPTED;
            p->extErrCount = 3;
        } else if (!p->wpInfo.attach) {
            st->err = WPAD_ERR_CORRUPTED;
            p->extErrCount = 3;
        } else if (p->extErrCount != 0) {
            st->err = WPAD_ERR_CORRUPTED;
            p->extErrCount--;
        }
    }

    if (p->lastExtErr == WPAD_ERR_OK && st->err == WPAD_ERR_CORRUPTED) {
        p->lastExtErr = WPAD_ERR_CORRUPTED;
    }

    if (p->lastExtDevType != p->devType) {
        p->lastExtErr = WPAD_ERR_INVALID;
    }

    // The extension data is delivered one report late
    if (p->lastExtErr == WPAD_ERR_OK) {
        p->extErrCount = 0;
        WPADiDecode(chan, p->lastExtData, p->lastExtSize, 0);

        if (p->devType == WPAD_DEV_FREESTYLE) {
            __parse_fs_data(chan, &status, p->lastExtData);
        } else if (p->devType == WPAD_DEV_CLASSIC ||
                   p->devType == WPAD_DEV_GUITAR ||
                   p->devType == WPAD_DEV_DRUM ||
                   p->devType == WPAD_DEV_TAIKO ||
                   p->devType == WPAD_DEV_TURNTABLE) {
            __parse_cl_data(chan, &status, p->devMode, p->lastExtData,
                            p->lastExtSize);
        } else if (p->devType == WPAD_DEV_BULK_1 ||
                   p->devType == WPAD_DEV_BULK_2 ||
                   p->devType == WPAD_DEV_BULK_3 ||
                   p->devType == WPAD_DEV_BULK_4 ||
                   p->devType == WPAD_DEV_BULK_5 ||
                   p->devType == WPAD_DEV_BULK_6 ||
                   p->devType == WPAD_DEV_BULK_7 ||
                   p->devType == WPAD_DEV_BULK_8) {
            __parse_bk_data(&status, p->lastExtData, p->lastExtSize);
        } else if (p->devType == WPAD_DEV_TRAIN) {
            __parse_tr_data(&status, p->lastExtData);
        } else if (p->devType == WPAD_DEV_29) {
            __parse_29_data(&status, p->lastExtData);
        } else if (p->devType == WPAD_DEV_BALANCE_CHECKER) {
            __parse_bl_data(chan, &status, p->devMode, p->lastExtData,
                        p->lastExtSize);
        } else if (p->devType == WPAD_DEV_VSM) {
            __parse_vs_data(chan, &status, p->dataFormat, p->lastExtData,
                            p->lastExtSize);
        } else if (p->devType == WPAD_DEV_MOTION_PLUS ||
                   p->devType == WPAD_DEV_MPLS_PT_FS ||
                   p->devType == WPAD_DEV_MPLS_PT_CLASSIC ||
                   p->devType == WPAD_DEV_MPLS_PT_UNKNOWN) {
            __parse_mp_data(chan, &status, p->devMode, p->lastExtData,
                        p->lastExtSize);
        }
    }

    err = st->err;
    st->err = p->lastExtErr;
    p->lastExtErr = err;
    p->lastExtDevType = p->devType;
    p->lastExtSize = size;
    memcpy(p->lastExtData, data, size);
}

static inline void __parse_button(u8 chan, WPADStatusEx* status, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    status->button = MAKE_BUTTON(data);
    p->wpInfo.nearempty = (data[RPT_BTN0] & 0x80) >> 7;
}

static inline void __parse_acc_data(s32 chan, WPADStatusEx** status, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    (*status)->accX = (s16)((s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                         ((data[1] >> 5) & 0x03)) -
                   p->devConfig.accX0g;
    (*status)->accY = (s16)((s16)((s16)(data[4] << 2) & (s16)0xFFFC) |
                         (s16)((data[2] >> 4) & 0x02)) -
                   p->devConfig.accY0g;
    (*status)->accZ = (s16)((s16)((s16)(data[5] << 2) & (s16)0xFFFC) |
                         (s16)((data[2] >> 5) & 0x02)) -
                   p->devConfig.accZ0g;
}

static void __a1_30_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
}

static void __a1_31_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __parse_acc_data(chan, &status, data);
}

static void __a1_32_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __wpadParseExt(chan, st, p->devMode, data + RPT32_EXT_OFFSET,
                   RPT32_EXT_LENGTH);
}

static void __a1_33_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __parse_acc_data(chan, &status, data);
    __parse_dpd_data(chan, &status, p->currentDpdCommand,
                     data + RPT33_DPD_OFFSET, RPT33_DPD_LENGTH);
}

static void __a1_34_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __wpadParseExt(chan, st, p->devMode, data + RPT34_EXT_OFFSET,
                   RPT34_EXT_LENGTH);
}

static void __a1_35_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __parse_acc_data(chan, &status, data);
    __wpadParseExt(chan, st, p->devMode, data + RPT35_EXT_OFFSET,
                   RPT35_EXT_LENGTH);
}

static void __a1_36_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __parse_dpd_data(chan, &status, p->currentDpdCommand,
                     data + RPT36_DPD_OFFSET, RPT36_DPD_LENGTH);
    __wpadParseExt(chan, st, p->devMode, data + RPT36_EXT_OFFSET,
                   RPT36_EXT_LENGTH);
}

static void __a1_37_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __parse_button(chan, st, data);
    __parse_acc_data(chan, &status, data);
    __parse_dpd_data(chan, &status, p->currentDpdCommand,
                     data + RPT37_DPD_OFFSET, RPT37_DPD_LENGTH);
    __wpadParseExt(chan, st, p->devMode, data + RPT37_EXT_OFFSET,
                   RPT37_EXT_LENGTH);
}

static void __a1_3d_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];

    __wpadParseExt(chan, st, p->devMode, data + RPT3D_EXT_OFFSET,
                   RPT3D_EXT_LENGTH);
}

// X acceleration and the upper half of the Z acceleration
static inline void __parse_acc_data_3e(s32 chan, WPADStatusEx* status, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    status->accX = (s16)((s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                         (s16)((data[1] >> 6) & 0x02)) -
                   p->devConfig.accX0g;
    status->accZ |= (s16)((s16)((s16)(data[2] << 3) & (s16)0xFF00) |
                          ((data[1] << 1) & 0xC0));
}

// Y acceleration and the lower half of the Z acceleration
static inline void __parse_acc_data_3f(s32 chan, WPADStatusEx* status, u8* data) {
    WPADCB* p = __rvl_p_wpadcb[chan];

    status->accY = (s16)((s16)((s16)(data[3] << 2) & (s16)0xFFFC) |
                         (s16)((data[1] >> 6) & 0x02)) -
                   p->devConfig.accY0g;
    status->accZ |= (s16)(((data[2] >> 1) & 0x30) | ((data[1] >> 3) & 0x0C));
}

static void __a1_3e_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;

    if (p->interleaveFlags == WPAD_ILBUF_NONE) {
        memset(st, 0, RX_BUFFER_SIZE);
    }

    st->button =
        ((data[RPT_BTN1] << 8) | data[RPT_BTN0]) & HID_BUTTON_MASK;
    p->wpInfo.nearempty = FALSE;
    __parse_acc_data_3e(chan, st, data);

    __parse_dpdex_data(chan, &status, RPT3E_DPD0, data + RPT3E_DPD0_OFFSET, 0);
    __parse_dpdex_data(chan, &status, RPT3E_DPD1, data + RPT3E_DPD1_OFFSET, 0);

    enabled = OSDisableInterrupts();

    p->interleaveFlags |= WPAD_ILBUF_BUF3E;

    if (p->interleaveFlags == WPAD_ILBUF_ALL) {
        st->accZ -= p->devConfig.accZ0g;
        p->rxBufIndex = p->rxBufIndex == 0;
        p->interleaveFlags = WPAD_ILBUF_NONE;
    }

    OSRestoreInterrupts(enabled);
}

static void __a1_3f_data_type(u8 chan, u8* data, WPADStatusEx* status) {
    WPADStatusEx* st = status;
    WPADCB* p = __rvl_p_wpadcb[chan];
    BOOL enabled;

    if (p->interleaveFlags == WPAD_ILBUF_NONE) {
        memset(st, 0, RX_BUFFER_SIZE);
    }

    st->button =
        ((data[RPT_BTN1] << 8) | data[RPT_BTN0]) & HID_BUTTON_MASK;
    p->wpInfo.nearempty = FALSE;
    __parse_acc_data_3f(chan, st, data);

    __parse_dpdex_data(chan, &status, RPT3F_DPD2, data + RPT3F_DPD2_OFFSET, 0);
    __parse_dpdex_data(chan, &status, RPT3F_DPD3, data + RPT3F_DPD3_OFFSET, 0);

    enabled = OSDisableInterrupts();

    p->interleaveFlags |= WPAD_ILBUF_BUF3F;

    if (p->interleaveFlags == WPAD_ILBUF_ALL) {
        st->accZ -= p->devConfig.accZ0g;
        p->rxBufIndex = p->rxBufIndex == 0;
        p->interleaveFlags = WPAD_ILBUF_NONE;
    }

    OSRestoreInterrupts(enabled);
}

static void __a1_unused_report(u8 chan, u8* data, WPADStatusEx* status) {
}
