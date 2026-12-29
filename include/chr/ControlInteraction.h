#pragma once
#ifndef CHR_CONTROL_INTERACTION_H
#define CHR_CONTROL_INTERACTION_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x807813C8.
class ControlInteractionBase : public ControlBase {
public:
    ControlInteractionBase(CharaTask* owner, int ctrlModeSub, int motionNo);
    virtual int Execute();  // slot 1, 0x801B7CD0

protected:
    void Init(const atn::Vector3& start, const atn::Vector3& end, float speed);

    // sizeof 0x40, the same for every class below.
    int mBlendTimer;              // +0x08
    atn::Vector3 mStartPosition;  // +0x0C
    atn::Vector3 mPrevPosition;   // +0x18
    atn::Vector3 mDirection;      // +0x24
    atn::Vector3 mEndPosition;    // +0x30, never read
    float mSpeed;                 // +0x3C
};

// Vtable 0x80781348.
class ControlDuckUnderA : public ControlInteractionBase {
public:
    ControlDuckUnderA(CharaTask* owner);  // 0x801B7EB4
    virtual int Execute();  // slot 1, 0x801B7F90
};

// Vtable 0x807812C8.
class ControlDuckUnderB : public ControlInteractionBase {
public:
    ControlDuckUnderB(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B805C
};

// Vtable 0x80781248.
class ControlDuckJoist : public ControlInteractionBase {
public:
    ControlDuckJoist(CharaTask* owner, const atn::Vector3& rotation);  // 0x801B8244
};

// Vtable 0x807811C8.
class ControlConstrict : public ControlInteractionBase {
public:
    ControlConstrict(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end, float speed);  // 0x801B8360
};

// Vtable 0x80781148.
class ControlBumpHead : public ControlInteractionBase {
public:
    ControlBumpHead(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B86CC
};

// Vtable 0x807810C8.
class ControlStepOn : public ControlInteractionBase {
public:
    ControlStepOn(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B8AD0
};

// Vtable 0x80781048.
class ControlThroughRope : public ControlInteractionBase {
public:
    ControlThroughRope(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B8DFC
};

// Vtable 0x80780FC8.
class ControlDiveIntoWater : public ControlInteractionBase {
public:
    ControlDiveIntoWater(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B9128
    virtual int Execute();  // slot 1, 0x801B9598
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801B9814

private:
    atn::Vector3 GetBodyPos() const;
};

}  // namespace chr

#endif  // CHR_CONTROL_INTERACTION_H
