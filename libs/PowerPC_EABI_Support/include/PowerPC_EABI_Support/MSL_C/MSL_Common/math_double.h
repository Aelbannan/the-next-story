#ifndef MSL_MATH_DOUBLE_H
#define MSL_MATH_DOUBLE_H
#include <types.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_parms.h"
#ifdef __cplusplus
extern "C" {
#endif

double atan(double x) _MSL_CANT_THROW;
double ceil(double x) _MSL_CANT_THROW;
double copysign(double x, double y) _MSL_CANT_THROW;
double cos(double x) _MSL_CANT_THROW;
double floor(double x) _MSL_CANT_THROW;
double frexp(double x, int* eptr) _MSL_CANT_THROW;
double ldexp(double value, int exp) _MSL_CANT_THROW;
double modf(double x, double* iptr) _MSL_CANT_THROW;
double sin(double x) _MSL_CANT_THROW;
double tan(double x) _MSL_CANT_THROW;
double acos(double x) _MSL_CANT_THROW;
double asin(double x) _MSL_CANT_THROW;
double atan2(double y, double x) _MSL_CANT_THROW;
double fmod(double x, double y) _MSL_CANT_THROW;
double pow(double x, double y) _MSL_CANT_THROW;
double sqrt(double x) _MSL_CANT_THROW;
double log(double x) _MSL_CANT_THROW;

inline float acosf(float x) _MSL_CANT_THROW {
    return acos(x);
}
inline float asinf(float x) _MSL_CANT_THROW {
    return asin(x);
}
inline float ceilf(float x) _MSL_CANT_THROW {
    return ceil(x);
}
inline float cosf(float x) _MSL_CANT_THROW {
    return cos(x);
}
inline float sinf(float x) _MSL_CANT_THROW {
    return sin(x);
}

inline float sqrtf(float x) _MSL_CANT_THROW {
    return sqrt(x);
}

inline float tanf(float x) _MSL_CANT_THROW {
    return tan(x);
}
inline float floorf(float x) _MSL_CANT_THROW {
    return floor(x);
}
inline float fmodf(float x, float y) _MSL_CANT_THROW {
    return fmod(x, y);
}

inline float powf(float x, float y) _MSL_CANT_THROW {
    return pow(x, y);
}

inline float modff(float x, float* iptr) _MSL_CANT_THROW {
    float frac;
    double intg;

    x = (double)x;
    frac = modf(x, &intg);
    *iptr = intg;

    return frac;
}

float fabsf(float) _MSL_CANT_THROW;

#ifdef __cplusplus
}
#endif
#endif
