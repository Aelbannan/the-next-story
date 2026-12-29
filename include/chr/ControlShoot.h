#pragma once
#ifndef CHR_CONTROL_SHOOT_H
#define CHR_CONTROL_SHOOT_H

#include "atn/Vector3.h"
#include "chr/ControlBase.h"
#include "db/Database.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80782008.
class ControlShoot : public ControlBase {
public:
    // 0x801C7918, creates the object with this skill id and these two vectors.
    ControlShoot(CharaTask* owner, int skillId, const atn::Vector3& position, const atn::Vector3& direction);

    virtual int Execute();  // slot 1, 0x801C815C

private:
    const db::Skill* mSkill;  // +0x08, looked up by id
    atn::Vector3 mPosition;   // +0x0C
    atn::Vector3 mDirection;  // +0x18
    int mPrevMotionNo;        // +0x24, motion to return to
    int mUnk28;               // +0x28, 1 at first, only set by the constructor
};

}  // namespace chr

#endif  // CHR_CONTROL_SHOOT_H
