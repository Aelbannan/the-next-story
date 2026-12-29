#pragma once
#ifndef CHR_CONTROL_USE_SKILL_H
#define CHR_CONTROL_USE_SKILL_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x807821E8.
class ControlUseSkill : public ControlBase {
public:
    ControlUseSkill(CharaTask* owner, const db::Skill* skill, CharaTask* target, int motionNo,
                    const char* node, float frame);  // 0x801C93C4
    virtual int Execute();  // slot 1, 0x801C951C

private:
    const db::Skill* mSkill;  // +0x08
    CharaTask* mTarget;       // +0x0C, the owner itself for a skill with mLaunchKind 4
    int mMotionNo;            // +0x10, motion, 106 without one
    float mHitFrame;          // +0x14, frame, 24 without one
    const atn::Matrix3x4* mNodeMatrix;  // +0x18
};

}  // namespace chr

#endif  // CHR_CONTROL_USE_SKILL_H
