#pragma once
#ifndef CHR_CONTROL_TURN_QUADRUPED_H
#define CHR_CONTROL_TURN_QUADRUPED_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80782170.
class ControlTurnQuadruped : public ControlBase {
public:
    ControlTurnQuadruped(CharaTask* owner, float angle);  // 0x801C8F10
    virtual int Execute();  // slot 1, 0x801C900C

private:
    float mAngle;                 // +0x08
    int mTurnRight;               // +0x0C
    atn::Vector3 mStartRotation;  // +0x10
};

}  // namespace chr

#endif  // CHR_CONTROL_TURN_QUADRUPED_H
