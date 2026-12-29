#pragma once
#ifndef CHR_CONTROL_DROP_DOWN_H
#define CHR_CONTROL_DROP_DOWN_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x807808A0.
class ControlDropDown : public ControlBase {
public:
    ControlDropDown(CharaTask* owner, const atn::Vector3& velocity);  // 0x801B2EDC
    virtual int Execute();  // slot 1, 0x801B3098

protected:
    float mStartInertia;           // +0x08, inertia of the owner at the start, never read
    atn::Vector3 mAcceleration;    // +0x0C
    int mFallTime;                 // +0x18
    atn::Vector3 mReturnPosition;  // +0x1C
    float mFallSpeed;              // +0x28
    bool mStuck;                   // +0x2C
    bool mUnk2D;                   // +0x2D, never read
    int mStuckTime;                // +0x30
};

// Vtable 0x80780820.
class ControlDropDownQuadruped : public ControlDropDown {
public:
    ControlDropDownQuadruped(CharaTask* owner, const atn::Vector3& velocity);  // 0x801B3E70
    virtual int Execute();  // slot 1, 0x801B3EEC
};

}  // namespace chr

#endif  // CHR_CONTROL_DROP_DOWN_H
