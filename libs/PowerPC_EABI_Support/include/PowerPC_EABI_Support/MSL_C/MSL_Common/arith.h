#ifndef _MSL_COMMON_ARITH_H
#define _MSL_COMMON_ARITH_H

#include <types.h>

typedef struct {
    int quot; /* quotient */
    int rem;  /* remainder */
} div_t;

#ifndef __MSL_NO_INLINE_ABS
#ifdef __cplusplus
// All C++ callers of the game call the function at 0x8067CE80.
extern "C" int abs(int __x);
#else
// 0x806FBAF0 has the instruction without the temporaries of an inline function.
#define abs(__x) __abs(__x)
#endif
#endif
long labs(long __x);
div_t div(s32 __numer, s32 __denom);

#endif
