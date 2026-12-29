#ifndef RVL_SDK_KPAD_KMPLS_H
#define RVL_SDK_KPAD_KMPLS_H
#include <types.h>

#include <revolution/KPAD.h>
#ifdef __cplusplus
extern "C" {
#endif

// Motion processing of the MotionPlus: angular velocity, angle and orientation.

// KMPLS.c
BOOL KMPLSIsInit(void);
void KMPLSSetKpadRingBuffer(s32 chan, KPADUnifiedWpadStatus* kp_ex, KPADUnifiedWpadStatus* kp_ex_ptr,
                 u32 kp_ex_count);
void KMPLSRead(s32 chan, KPADMPStatus* status, s32 idx, s32 count, void* samples,
                 f64 interval);
void KMPLSSetSamplingCallback(void (*callback)(s32 chan, KPADMPStatus* status));

// Removed by the linker, see KMPLSInit in KMPLS.c
void KMPLSInit(void* workarea);
void KMPLSReset(s32 chan);
void KMPLSSetAngle(s32 chan, f32 x, f32 y, f32 z);
void KMPLSSetDirection(s32 chan, KPADMPDir* dir);
void KMPLSInitZeroPlayParam(s32 chan);
void KMPLSInitZeroDriftParam(s32 chan);
void KMPLSGetZeroDriftParam(s32 chan, f32* param1, s32* param2, f32* param3);
void KMPLSInitDirReviseParam(s32 chan);
void KMPLSSetDirReviseBase(s32 chan, KPADMPDir* dir);
void KMPLSInitAccReviseParam(s32 chan);
void KMPLSInitDpdReviseParam(s32 chan);
void KMPLSInitLimitDamp(void);
void KMPLSStartCalibration(s32 chan);
f32 KMPLSIsEnableZeroPlay(s32 chan);

// KZMplsTestSub.c: helpers for vectors and orientations
extern KPADMPDir e_dir;

s32 __KMPLS_f2i(f32 x);
f32 __KMPLS_normalize_Fxyz(Vec* v);
void __KMPLS_normalize_directionXYZ(KPADMPDir* dir, f32 limit);
void __KMPLS_make_vec_dir(KPADMPDir* m, Vec* a, Vec* b);
void __KMPLS_mult_dir(KPADMPDir* m, KPADMPDir* a, KPADMPDir* out);
void __KMPLS_linear_Direction(KPADMPDir* a, KPADMPDir* b, KPADMPDir* out, f32 t);

#ifdef __cplusplus
}
#endif
#endif
