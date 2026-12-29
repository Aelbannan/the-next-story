#ifndef RVL_SDK_AXFX_SRC_COEF_H
#define RVL_SDK_AXFX_SRC_COEF_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

// Four coefficients of a 12 kHz filter
f32* __AXFXGetSrcCoef(u32 i);


#ifdef __cplusplus
}
#endif
#endif
