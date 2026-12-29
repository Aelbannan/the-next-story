#pragma once
#ifndef CHR_CONTROL_ATTRACT_HATE_CHARGE_H
#define CHR_CONTROL_ATTRACT_HATE_CHARGE_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80780F50.
class ControlAttractHateCharge : public ControlBase {
public:
    ControlAttractHateCharge(CharaTask* owner);  // 0x801B73F0
    virtual int Execute();  // slot 1, 0x801B74FC
    virtual void Cancel();  // slot 5, 0x801B779C

private:
    float mTimer;  // +0x08
};

// Vtable 0x80780ED8.
class ControlOverdrive : public ControlBase {
public:
    ControlOverdrive(CharaTask* owner, int skillId);  // 0x801B77DC

    virtual int Execute();  // slot 1, 0x801B79D8

    int mSkillId;     // +0x08
    bool mApplied;    // +0x0C, the skill has been applied
    bool mEfpPlayed;  // +0x0D, set when the effect of the skill has been started
};

}  // namespace chr

#endif  // CHR_CONTROL_ATTRACT_HATE_CHARGE_H
