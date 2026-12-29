#ifndef RVL_SDK_KPAD_H
#define RVL_SDK_KPAD_H
#include <types.h>

#include <revolution/MTX.h>
#include <revolution/WPAD.h>

#ifndef __MWERKS__
// PC port: Aurora also defines this, but its KPADStatus has 132 bytes against 240
// here. Without another name the linker would bind the game to that function.
#define KPADRead tns_KPADRead
#endif
#ifdef __cplusplus
extern "C" {
#endif

#define KPAD_MAX_SAMPLES 16

typedef enum
{
	KPAD_ERR_OK	= 0,
} KPADResult;

typedef enum {
	KPAD_CHAN0 = WPAD_CHAN0,
	KPAD_CHAN1 = WPAD_CHAN1,
	KPAD_CHAN2 = WPAD_CHAN2,
	KPAD_CHAN3 = WPAD_CHAN3,

	KPAD_MAX_CONTROLLERS = WPAD_MAX_CONTROLLERS,

	KPAD_CHAN_INVALID = WPAD_CHAN_INVALID
} KPADChannel;

typedef enum {
    KPAD_MPLS_ZERO_DRIFT_LOOSE,
    KPAD_MPLS_ZERO_DRIFT_STANDARD,
    KPAD_MPLS_ZERO_DRIFT_TIGHT
} KPADMplsZeroDriftMode;

typedef WPADCallback KPADCallback;

typedef WPADSamplingCallback KPADSamplingCallback;
typedef WPADConnectCallback KPADConnectCallback;
typedef WPADExtensionCallback KPADExtensionCallback;

typedef union KPADEXStatus {
    struct {
        Vec2 stick;    // at 0x0
        Vec acc;       // at 0x8
        f32 acc_value; // at 0x14
        f32 acc_speed; // at 0x18
    } fs;              // at 0x0

    struct {
        u32 hold;     // at 0x0
        u32 trig;     // at 0x4
        u32 release;  // at 0x8
        Vec2 lstick;  // at 0xC
        Vec2 rstick;  // at 0x14
        f32 ltrigger; // at 0x1C
        f32 rtrigger; // at 0x20
    } cl;             // at 0x0

    struct {          // Wii Balance Board
        f64 tgc_weight;         // at 0x0
        f64 sample[4];          // at 0x8
        f64 weight_ave[4];      // at 0x28
        s32 err;                // at 0x48
        s32 tgc_weight_err;     // at 0x4C
    } wbc;            // at 0x0
} KPADEXStatus;

// Orientation of the MotionPlus as three axes
typedef struct KPADMPDir {
    Vec X; // at 0x0
    Vec Y; // at 0xC
    Vec Z; // at 0x18
} KPADMPDir;

typedef struct KPADMPStatus {
    Vec mpls;      // at 0x0: angular velocity
    Vec angle;     // at 0xC
    KPADMPDir dir; // at 0x18
} KPADMPStatus;

typedef struct KPADStatus {
    u32 hold;               // at 0x0
    u32 trig;               // at 0x4
    u32 release;            // at 0x8
    Vec acc;                // at 0xC
    f32 acc_value;          // at 0x18
    f32 acc_speed;          // at 0x1C
    Vec2 pos;               // at 0x20
    Vec2 vec;               // at 0x28
    f32 speed;              // at 0x30
    Vec2 horizon;           // at 0x34
    Vec2 hori_vec;          // at 0x3C
    f32 hori_speed;         // at 0x44
    f32 dist;               // at 0x48
    f32 dist_vec;           // at 0x4C
    f32 dist_speed;         // at 0x50
    Vec2 acc_vertical;      // at 0x54
    u8 dev_type;            // at 0x5C
    s8 wpad_err;            // at 0x5D
    s8 dpd_valid_fg;        // at 0x5E
    u8 data_format;         // at 0x5F
    KPADEXStatus ex_status; // at 0x60
    KPADMPStatus mpls;      // at 0xB0
} KPADStatus;

typedef struct KPADUnifiedWpadStatus {
    union {
        WPADStatus core;
        WPADFSStatus fs;
        WPADCLStatus cl;
        WPADTRStatus tr;
        WPADBLStatus bl;
        WPADMPStatus mp;
        WPADBKStatus bk;
    } u;        // at 0x0
    u8 fmt;     // at 0x40
    u8 padding; // at 0x41
} KPADUnifiedWpadStatus;

KPADConnectCallback KPADSetConnectCallback(s32 chan, KPADConnectCallback cb);

void KPADSetBtnRepeat(s32 chan, f32, f32);

void KPADSetPosParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetHoriParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetDistParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetAccParam(s32 chan, f32 playRadius, f32 sensitivity);

s32 KPADRead(s32 chan, KPADStatus* samples, u32 length);
s32 KPADReadEx(s32 chan, KPADStatus* samples, u32 length, KPADResult* result);

void KPADEnableDPD(s32 chan);
void KPADDisableDPD(s32 chan);
void KPADEnableAimingMode(s32 chan);
u8 KPADIsEnableAimingMode(s32 chan);
f32 KPADGetSensorHeight(s32 chan);
void KPADGetMplsZeroDriftMode(s32 chan, KPADMplsZeroDriftMode* mode);

void KPADInit();
void KPADInitEx(KPADUnifiedWpadStatus* uwStatus, u32 length);

void KPADReset();

#ifdef __cplusplus
}
#endif
#endif
