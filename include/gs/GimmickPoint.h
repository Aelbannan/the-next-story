#pragma once
#ifndef GS_GIMMICKPOINT_H
#define GS_GIMMICKPOINT_H

#include "atn/Vector3.h"
#include "gs/BaseLocation.h"

namespace gs {

// One gimmick placed in a scene. GameScene +0x104 holds atn::SimpleArray<gs::GimmickPoint> and passes each
// element to the gimmick factory at 0x803EC374. sizeof 0x80; member types and array bounds follow the
// generated copy in SimpleArray::Resize (0x803C8C6C).
// The names of the members are descriptive, unless a comment says something else.
struct GimmickPoint : public BaseLocation {
    int mNumber;             // +0x10, number in the file
    float mRotationY;        // +0x14, becomes the y component of the gimmick rotation
    int mGimmickId;          // +0x18, kind * 1000 + number
    int mNo;                 // +0x1C, instance number
    int mIntParams[8];       // +0x20, meaning depends on the gimmick
    float mFloatParams[8];   // +0x40, meaning depends on the gimmick
    PointCondition mCondition;        // +0x60
    PointConditionSub mConditionSub;  // +0x70
    int mEnable;             // +0x7C, gimmicks ignore the player while this is 0
};

}  // namespace gs

#endif  // GS_GIMMICKPOINT_H
