#pragma once
#ifndef ATN_MATHUTIL_H
#define ATN_MATHUTIL_H

static const float PI = 3.1415927f;

// Absolute value by a comparison, unlike fabsf. Its argument is computed three times in the "equal" of AnimEngine.cpp,
// so a macro; the name and the place are descriptive.
#define ABS(x) ((x) < 0 ? -(x) : (x))

namespace atn {

// They keep the first value if both are equal, unlike the macros MIN and MAX. The names are descriptive.
template <typename T>
inline T Min(T a, T b) {
    return a <= b ? a : b;
}

template <typename T>
inline T Max(T a, T b) {
    return a >= b ? a : b;
}

// Limits a value to a range. Inlined in MapTask::Query and MapPartsRain::SetTask; the name is
// descriptive. The parameters are
// references: the game keeps the literals 0 and 0x1000 of a call as objects in .sdata (0x8087E0D8 and 0x8087E0D0).
template <typename T>
inline T Clamp(const T& value, const T& min, const T& max) {
    return value < min ? min : value > max ? max : value;
}

// The value between two floats. Inferred: Event::Camera::UpdateFocus and eff::CalcLightElement read the first value
// once and use the copy twice, which Lerp does not do. The name is descriptive.
inline float Interpolate(const float& from, const float& to, float rate) {
    float start = from;
    return rate * (to - start) + start;
}

// The value between a and b. One template without `inline` for all types: the game emits its instances (0x800F7260
// Vector3, 0x800F84D8 Vector2, 0x800F8524 float) behind the inline functions that the same code mentions later, and the
// float one has references as well.
template <typename T>
T Lerp(const T& a, const T& b, float rate) {
    return (b - a) * rate + a;
}

// Reads a number of 16 bits with the scale in GQR6. Inline asm: C++ cannot use that register. Inlined in
// atn/ChunkFile.cpp and atn/LayerOcclusionCPU.cpp; the name and the place are descriptive.
inline float ReadScaledValue(register const short* value) {
    register float result;
    asm {
        psq_l result, 0(value), 1, 6
    }
    return result;
}

}  // namespace atn

#endif  // ATN_MATHUTIL_H
