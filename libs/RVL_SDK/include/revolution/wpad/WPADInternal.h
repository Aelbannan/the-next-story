#ifndef RVL_SDK_WPAD_INTERNAL_H
#define RVL_SDK_WPAD_INTERNAL_H
#include <types.h>

// Public API
#include <revolution/WPAD/WPAD.h>
#include <revolution/WPAD/WPADHIDParser.h>
#include <revolution/WPAD/WPADMem.h>
#ifdef __cplusplus
extern "C" {
#endif

#define RX_BUFFER_SIZE ROUND_UP(sizeof(WPADStatusEx), 32)

#define WPAD_CONFIG_BLOCK_CHECKSUM_BIAS 0x55
#define WPAD_MAX_CONFIG_BLOCKS 2

#define WPAD_DPD_CONFIG_BLOCK_CHECKSUM 10
#define WPAD_DPD_CONFIG_BLOCK_SIZE 11

#define WPAD_DEV_CONFIG_BLOCK_CHECKSUM 9
#define WPAD_DEV_CONFIG_BLOCK_SIZE 10

#define DPD_CFG_OBJ_BL 0
#define DPD_CFG_OBJ_BR 1
#define DPD_CFG_OBJ_TR 2
#define DPD_CFG_OBJ_TL 3

/*
 * Wiimote memory addresses
 */
// clang-format off
#define WM_ADDR_MEM_DEV_CONFIG_0 WM_MEM_ADDR(0x0000)
#define WM_ADDR_MEM_GAME_INFO_0  WM_MEM_ADDR(0x002A)
#define WM_ADDR_MEM_GAME_INFO_1  WM_MEM_ADDR(0x0062)
#define WM_ADDR_MEM_176C         WM_MEM_ADDR(0x176C)
#define WM_ADDR_MEM_1770         WM_MEM_ADDR(0x1770)
// clang-format on

/*
 * Wiimote extension register addresses
 */
// clang-format off
// Speaker register addresses
#define WM_REG_SPEAKER_01 WM_EXT_REG_ADDR(SPEAKER, 0x01)
#define WM_REG_SPEAKER_08 WM_EXT_REG_ADDR(SPEAKER, 0x08)
#define WM_REG_SPEAKER_09 WM_EXT_REG_ADDR(SPEAKER, 0x09)

// Extension register addresses
#define WM_REG_EXTENSION_CONFIG         WM_EXT_REG_ADDR(EXTENSION, 0x20)
#define WM_REG_EXTENSION_40             WM_EXT_REG_ADDR(EXTENSION, 0x40)
#define WM_REG_EXTENSION_CERT_PARAM     WM_EXT_REG_ADDR(EXTENSION, 0x50)
#define WM_REG_EXTENSION_F0             WM_EXT_REG_ADDR(EXTENSION, 0xF0)
#define WM_REG_EXTENSION_CERT_CHALLENGE WM_EXT_REG_ADDR(EXTENSION, 0xF1)
#define WM_REG_EXTENSION_F2             WM_EXT_REG_ADDR(EXTENSION, 0xF2)
#define WM_REG_EXTENSION_F3             WM_EXT_REG_ADDR(EXTENSION, 0xF3)
#define WM_REG_EXTENSION_EXT_TYPE_2     WM_EXT_REG_ADDR(EXTENSION, 0xF6)
#define WM_REG_EXTENSION_CERT_PROBE     WM_EXT_REG_ADDR(EXTENSION, 0xF7)
#define WM_REG_EXTENSION_FA             WM_EXT_REG_ADDR(EXTENSION, 0xFA)
#define WM_REG_EXTENSION_FB             WM_EXT_REG_ADDR(EXTENSION, 0xFB)
#define WM_REG_EXTENSION_DEV_MODE       WM_EXT_REG_ADDR(EXTENSION, 0xFE)
#define WM_REG_EXTENSION_ID_BYTE        WM_EXT_REG_ADDR(EXTENSION, 0xFF)

// MotionPlus register addresses (before it is initialized)
#define WM_REG_MOTION_PLUS_F0       WM_EXT_REG_ADDR(MOTION_PLUS, 0xF0)
#define WM_REG_MOTION_PLUS_DEV_MODE WM_EXT_REG_ADDR(MOTION_PLUS, 0xFE)
#define WM_REG_MOTION_PLUS_ID_BYTE  WM_EXT_REG_ADDR(MOTION_PLUS, 0xFF)

// IR camera register addresses
#define WM_REG_DPD_CONFIG_BLOCK_1 WM_EXT_REG_ADDR(DPD, 0x00)
#define WM_REG_DPD_CONFIG_BLOCK_2 WM_EXT_REG_ADDR(DPD, 0x1A)
#define WM_REG_DPD_30             WM_EXT_REG_ADDR(DPD, 0x30)
#define WM_REG_DPD_DATA_FORMAT    WM_EXT_REG_ADDR(DPD, 0x33)
// clang-format on

#define WM_EXTENSION_CONFIG_SIZE 0x20 // 0xA40020 - 0xA4003F

typedef enum {
    WPAD_STATE_EXT_UNINITIALIZED,
    WPAD_STATE_EXT_INITIALIZED,
    WPAD_STATE_EXT_ENCRYPTED,
    WPAD_STATE_EXT_ENCRYPTED_3RD,
} WPADExtensionState;

typedef enum {
    WPAD_RADIO_QUALITY_GOOD, // 80+
    WPAD_RADIO_QUALITY_BAD   // 80-
    // if radioQuality calculation == 80, state stays the same
} WPADRadioQuality;

typedef enum {
    WPAD_ILBUF_NONE = 0,

    WPAD_ILBUF_BUF3E = (1 << 0),
    WPAD_ILBUF_BUF3F = (1 << 1),

    WPAD_ILBUF_ALL = WPAD_ILBUF_BUF3E | WPAD_ILBUF_BUF3F,
} WPADInterleaveBufferFlags;

typedef struct WPADCommand {
    u32 reportID;              // at 0x0
    u8 dataBuf[RPT_MAX_SIZE];  // at 0x4
    u16 dataLength;             // at 0x1A
    u8* dstBuf;                 // at 0x1C
    u16 readLength;            // at 0x20
    u32 readAddress;           // at 0x24
    WPADInfo* statusReportOut; // at 0x28
    WPADCallback cmdCB;        // at 0x2C
} WPADCommand;

typedef struct WPADCommandQueue {
    s8 front;            // at 0x1
    s8 back;             // at 0x0
    WPADCommand* buffer; // at 0x4
    u32 capacity;        // at 0x8
} WPADCommandQueue;

typedef struct WPADDevConfig {
    DPDObject dpd[WPAD_MAX_DPD_OBJECTS]; // at 0x0

    s16 accX0g; // at 0x20
    s16 accY0g; // at 0x22
    s16 accZ0g; // at 0x24

    s16 accX1g; // at 0x26
    s16 accY1g; // at 0x28
    s16 accZ1g; // at 0x2A

    u8 motor;  // at 0x2C
    u8 volume; // at 0x2D
    u8 UNK_0x2E[2];
} WPADDevConfig;

// Calibration of one MotionPlus speed mode
typedef struct WPADMPConfig {
    f32 pitchZero;  // at 0x0
    f32 pitchScale; // at 0x4
    f32 yawZero;    // at 0x8
    f32 yawScale;   // at 0xC
    f32 rollZero;   // at 0x10
    f32 rollScale;  // at 0x14
    s32 degrees;    // at 0x18
} WPADMPConfig;

typedef struct WPADExtConfig {
    union {
        struct WPADFSConfig {
            s16 stickXCenter; // at 0x0
            s16 stickXMin;    // at 0x2
            s16 stickXMax;    // at 0x4
            s16 stickYCenter; // at 0x6
            s16 stickYMin;    // at 0x8
            s16 stickYMax;    // at 0xA

            s16 accX0g; // at 0xC
            s16 accY0g; // at 0xE
            s16 accZ0g; // at 0x10

            s16 accX1g; // at 0x12
            s16 accY1g; // at 0x14
            s16 accZ1g; // at 0x16
        } fs;

        struct WPADCLConfig {
            s16 lStickXCenter; // at 0x0
            s16 lStickXMin;    // at 0x2
            s16 lStickXMax;    // at 0x4
            s16 lStickYCenter; // at 0x6
            s16 lStickYMin;    // at 0x8
            s16 lStickYMax;    // at 0xA

            s16 rStickXCenter; // at 0xC
            s16 rStickXMin;    // at 0xE
            s16 rStickXMax;    // at 0x10
            s16 rStickYCenter; // at 0x12
            s16 rStickYMin;    // at 0x14
            s16 rStickYMax;    // at 0x16

            u8 triggerLZero; // at 0x18
            u8 triggerRZero; // at 0x19
        } cl;
    } u;

    struct {
        WPADMPConfig fast; // at 0x1C
        WPADMPConfig slow; // at 0x38
        u32 crc;           // at 0x54
        u16 id;            // at 0x58
    } mp;
} WPADExtConfig; // size 0x5C

// Numbers of the MotionPlus certification: the first word is the number of
// words that follow
#define WPAD_MP_CERT_NUM_SIZE 18
#define WPAD_MP_CERT_WORK_SIZE 66

typedef struct WPADMPCertNum {
    u32 word[WPAD_MP_CERT_NUM_SIZE];
} WPADMPCertNum;

// vsmCallback, noParseMplsCount, blcBattery, parseMPBuf, mplsUptimeMs and pendingPwmDuty are named as in the public
// decompilation github.com/robojumper/sdk_2009-12-11 (WPAD.h).
typedef struct WPADCB {
    WPADGameInfo gameInfo; // at 0x0
    s32 gameInfoErr[2];    // at 0x38 (github.com/ACreTeam/cf-decomp)
    u8 rxBufMain[RX_BUFFER_SIZE] ALIGN(32); // at 0x40
    u8 rxBufs[2][RX_BUFFER_SIZE] ALIGN(32); // at 0xA0
    WPADCommandQueue stdCmdQueue;      // at 0x160
    WPADCommand stdCmdQueueList[24];   // at 0x16C
    WPADCommandQueue extCmdQueue;      // at 0x5EC
    WPADCommand extCmdQueueList[12];   // at 0x5F8
    WPADInfo wpInfo;                   // at 0x838
    WPADInfo* wpInfoOut;               // at 0x850
    WPADDevConfig devConfig;           // at 0x854
    WPADExtConfig extConfig;           // at 0x884
    WPADCallback cmdBlkCB;             // at 0x8E0
    WPADExtensionCallback extensionCB; // at 0x8E4
    WPADConnectCallback connectCB;     // at 0x8E8
    WPADSamplingCallback samplingCB;   // at 0x8EC
    void* samplingBuf;                 // at 0x8F0
    u32 samplingBufIndex;              // at 0x8F4
    u32 samplingBufSize;               // at 0x8F8
    u32 dataFormat;                    // at 0x8FC
    s32 status;                        // at 0x900
    u8 statusReqBusy;                  // at 0x904
    u8 devType;                        // at 0x905
    u8 devMode;                        // at 0x906
    s8 devHandle;                      // at 0x907
    s32 UNK_0x908;
    u8 rxBufIndex; // at 0x90C
    s8 UNK_0x90D;
    u8 defaultDpdSize;         // at 0x90E
    u8 currentDpdCommand;      // at 0x90F
    u8 pendingDpdCommand;      // at 0x910
    u8 radioQuality;           // at 0x911
    u8 radioQualityOkMs;       // at 0x912
    u8 audioFrames;            // at 0x913
    u32 motorBusy;             // at 0x914
    BOOL motorRunning;         // at 0x918
    BOOL used;                 // at 0x91C
    BOOL handshakeFinished;    // at 0x920
    s32 configIndex;           // at 0x924
    OSThreadQueue threadQueue; // at 0x928
    WPADCallback vsmCallback;  // at 0x930
    u8 mpModeBusy;       // at 0x934
    u8 mpModeReadBuf[2]; // at 0x935 (device mode, device type)
    u8 mpModeRetryCount; // at 0x937
    u8 mpModeRequest;    // at 0x938
    u8 noParseMplsCount; // at 0x939
    u8 UNK_0x93A;
    u8 mpExtConnected; // at 0x93B
    u8 UNK_0x93C;
    u8 mpState;                            // at 0x93D
    u8 certParamOffset;                    // at 0x93E
    u8 certRetryCount;                     // at 0x93F
    u16 certWorkCount;                     // at 0x940
    s16 certWait;                          // at 0x942
    s8 certChallenge;                      // at 0x944
    u8 certBusy;                           // at 0x945
    s8 certResult;                         // at 0x946
    s8 certStage;                          // at 0x947
    u32* certParamPtr;                     // at 0x948
    u32 certParamX[WPAD_MP_CERT_NUM_SIZE]; // at 0x94C
    u32 certParamY[WPAD_MP_CERT_NUM_SIZE]; // at 0x994
    u32 certWork[WPAD_MP_CERT_WORK_SIZE];  // at 0x9DC
    s32 UNK_0xAE4;
    s64 lastControllerDataUpdate; // at 0xAE8
    u16 filterDiffAcc;            // at 0xAF0
    u16 filterDiffDpd;            // at 0xAF2
    u16 filterDiffExt;            // at 0xAF4
    u16 filterDiffMp;             // at 0xAF6
    u16 filterSameAcc;            // at 0xAF8
    u16 filterSameDpd;            // at 0xAFA
    u16 filterSameExt;            // at 0xAFC
    u16 filterSameMp;             // at 0xAFE
    s64 lastReportSendTime;       // at 0xB00
    u8 UNK_0xB08;
    u8 calibrated;         // at 0xB09
    u16 comboHeld;         // at 0xB0A
    u8 encryptionKey[16];  // at 0xB0C
    u8 decryptAddTable[8]; // at 0xB1C
    u8 decryptXorTable[8]; // at 0xB24
    u8 wmReadDataBuf[64];  // at 0xB2C
    u8* wmReadDataPtr;     // at 0xB6C
    u32 wmReadAddress;     // at 0xB70
    int wmReadHadError;    // at 0xB74
    u16 wmReadLength;      // at 0xB78
    s8 UNK_0xB7A;
    u8 radioSensitivity;    // at 0xB7B
    u16 copyOutCount;       // at 0xB7C
    u8 sleeping;            // at 0xB7E
    u8 lastReportID;        // at 0xB7F
    WPADCallback getInfoCB; // at 0xB80
    u8 getInfoBusy;         // at 0xB84
    u8 extState;            // at 0xB85
    u8 contReport;          // at 0xB86
    u8 blcBattery;       // at 0xB87
    u8 savedDevType;     // at 0xB88
    u8 extWasDetached;   // at 0xB89
    s16 extDetachedWait; // at 0xB8A
    WPADMemBlock memBlock; // at 0xB8C
    WPADCallback mpModeCB; // at 0xBA0
    u8 parseMPBuf;        // at 0xBA4
    u8 certProbe;         // at 0xBA5
    u8 dpdBusy;           // at 0xBA6
    u8 interleaveFlags;   // at 0xBA7
    u32 mpModeReadAddress; // at 0xBA8
    u8 mpModeState;        // at 0xBAC
    u8 mplsUptimeMs;       // at 0xBAD
    s8 certPassed;         // at 0xBAE
    u8 UNK_0xBAF[0xBB1 - 0xBAF];
    u8 mpVersion;          // at 0xBB1
    u16 lastMpId;         // at 0xBB2
    u32 lastMpCrc;        // at 0xBB4
    u8 extErrCount;       // at 0xBB8
    s8 lastExtErr;        // at 0xBB9
    u8 lastExtSize;       // at 0xBBA
    u8 lastExtDevType;    // at 0xBBB
    u8 vsFirmware;        // at 0xBBC
    u8 pendingPwmDuty;    // at 0xBBD
    s8 UNK_0xBBE;
    u8 UNK_0xBBF;
    u8 lastExtData[32]; // at 0xBC0
} WPADCB;

extern WPADCB* __rvl_p_wpadcb[WPAD_MAX_CONTROLLERS];

void WPADiInitSub(void);

void WPADiExcludeButton(s32 chan);
void WPADiCopyOut(s32 chan);

BOOL WPADiSendSetPort(WPADCommandQueue* pQueue, u8 port,
                      WPADCallback pCallback);
BOOL WPADiSendSetReportType(WPADCommandQueue* pQueue, s32 format,
                            BOOL contReport, WPADCallback pCallback);
BOOL WPADiSendEnableDPD(WPADCommandQueue* pQueue, BOOL enable,
                        WPADCallback pCallback);
BOOL WPADiSendEnableSpeaker(WPADCommandQueue* pQueue, BOOL enable,
                            WPADCallback pCallback);
BOOL WPADiSendGetContStat(WPADCommandQueue* pQueue, WPADInfo* pInfo,
                          WPADCallback pCallback);
BOOL WPADiSendWriteDataCmd(WPADCommandQueue* pQueue, u8 cmd, u32 addr,
                           WPADCallback pCallback);
BOOL WPADiSendWriteData(WPADCommandQueue* pQueue, const void* pSrc, u32 len,
                        u32 addr, WPADCallback pCallback);
BOOL WPADiSendReadData(WPADCommandQueue* pQueue, void* pDst, u16 len, u32 addr,
                       WPADCallback pCallback);
BOOL WPADiSendStreamData(WPADCommandQueue* pQueue, const void* pData, u16 len);
BOOL WPADiSendMuteSpeaker(WPADCommandQueue* pQueue, BOOL mute,
                          WPADCallback pCallback);
BOOL WPADiSendDPDCSB(WPADCommandQueue* pQueue, BOOL enable,
                     WPADCallback pCallback);

void WPADiClearQueue(WPADCommandQueue* pQueue);
BOOL WPADiPushCommand(WPADCommandQueue* pQueue, WPADCommand command);
BOOL WPADiGetCommand(const WPADCommandQueue* pQueue, WPADCommand* pCommand);
BOOL WPADiPopCommand(WPADCommandQueue* pQueue);
BOOL WPADiIsAvailableCmdQueue(const WPADCommandQueue* pQueue, s8 num);
int LINTCmp(const u32* a, const u32* b);
void LINTLshift(u32* dst, const u32* src, u32 shift);
int LINTMsb(const u32* a);
void LINTSub(u32* dst, const u32* a, const u32* b);
void LINTMul(u32* dst, const u32* a, const u32* b);


u16 _WPADGetStackBufferStatus(s32 chan);
u16 _WPADGetModuleBufferStatus(s32 chan);

void __WPADShutdown(void);
void __WPADReconnect(void);

BOOL WPADIsEnabledVSM(void);
BOOL WPADIsEnabledTRN(void);
BOOL WPADIsEnabledGTR(void);
BOOL WPADIsEnabledDRM(void);
BOOL WPADIsEnabledTKO(void);
BOOL WPADIsEnabledTBL(void);
BOOL WPADIsEnabledBLK(void);
BOOL WPADIsEnabledWBC(void);

void WPADiGetMplsCalibration(s32 chan, WPADMPConfig* pFast, WPADMPConfig* pSlow);

void WPADiCreateKey(s32 chan);
void WPADiCreateKeyFor3rd(s32 chan);
void WPADiDecode(s32 chan, u8* data, u16 size, s32 offset);

#ifdef __cplusplus
}
#endif
#endif
