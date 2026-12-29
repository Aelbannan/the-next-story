#pragma once
#ifndef ATN_ANIMENGINE_H
#define ATN_ANIMENGINE_H

#include "atn/Vector4.h"

namespace atn {

// Piece of an animation curve between two keys. sizeof 0x28. The curve is that of Autodesk Maya: AnimEngine.cpp has the
// functions of its sample animEngine.c. The name of this class is descriptive.
class AnimSegment {
public:
    // A key is (time, value, x of the tangent, y of the tangent). 0x80507794.
    AnimSegment(const Vector4& start, const Vector4& end, float time, bool weighted);

    float Evaluate();  // 0x805077F4, name descriptive: value at the time

private:
    float mX[4];     // +0x00, control points
    float mY[4];     // +0x10
    float mTime;     // +0x20
    bool mWeighted;  // +0x24, false: the tangents only give the slope (Hermite)
};

}  // namespace atn

#endif  // ATN_ANIMENGINE_H
