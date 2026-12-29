#pragma once
#ifndef CHR_CONTROL_SITTING_H
#define CHR_CONTROL_SITTING_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80782260.
class ControlSitting : public ControlBase {
public:
    ControlSitting(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& seat,
                   const atn::Vector3& rotation);  // 0x801C9B24
    virtual int Execute();  // slot 1, 0x801C9C68

private:
    bool IsStickFront() const;  // removed by the linker, the name is descriptive

    atn::Vector3 mStartPosition;  // +0x08
    atn::Vector3 mSeatPosition;   // +0x14
    atn::Vector3 mStartRotation;  // +0x20
    atn::Vector3 mSeatRotation;   // +0x2C
    int mTimer;                   // +0x38, starts at 8
};

}  // namespace chr

#endif  // CHR_CONTROL_SITTING_H
