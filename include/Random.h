#pragma once
#ifndef RANDOM_H
#define RANDOM_H

#include <stdlib.h>

// 0 to 1 in steps of 0.001. The order of the constants in gmk::Banana's pool (2.0 before 1000.0, 0x8088647C)
// shows that the expression is expanded in place, not in an inline function. The macro name is descriptive.
#define RANDOM_RATE() ((rand() % 1001) / 1000.0f)

// Always inlined; the name is descriptive.
inline float GetRandom(float min, float max) {
    return min + (max - min) * RANDOM_RATE();
}

// 0x802A40A8; the name is descriptive.
inline float GetRandomFloat(float min, float max) {
    return min + (max - min) * (rand() / 32767.0f);
}

#endif  // RANDOM_H
