#pragma once
#ifndef ATN_MOTIONBUFFER_H
#define ATN_MOTIONBUFFER_H

#include "atn/Quaternion.h"
#include "atn/Vector3.h"

namespace atn {

// Pose of one node, sizeof 0x2C (element stride in Model::CreateMotionBuffers).
// 0x800A08E0 zeroes everything except the last vector, which is set to 1.
// Member names without a source in their comment are descriptive.
class MotionBuffer {
public:
    // Bits of mFlags, the parts that the motion has. Names descriptive.
    enum { FLAG_TRANSLATION = 1, FLAG_ROTATION = 2, FLAG_SCALE = 4 };
    MotionBuffer() { Clear(); }  // 0x8008A4B0

    void Clear();  // 0x800A08E0, name descriptive

    unsigned int mFlags;   // +0x00
    Vector3 mTranslation;  // +0x04
    Quaternion mRotation;  // +0x10
    Vector3 mScale;        // +0x20
};

}  // namespace atn

#endif  // ATN_MOTIONBUFFER_H
