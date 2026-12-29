#pragma once
#ifndef ENEMYSEALIZERD_H
#define ENEMYSEALIZERD_H

#include "EnemyTask.h"
#include "atn/LH_Binary.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x14F8 (operator new before 0x805A6138). Constructor 0x803545E0, destructor 0x8035598C, vtable 0x807896B8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemySeaLizerd : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_JUMP_OUT = 6, ACTION_MODE_THROW = 7 };

    EnemySeaLizerd(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemySeaLizerd() {}                    // slot 0  0x8035598C
    virtual bool Query();                           // slot 1  0x80354874
    void ControlAppear();  // ACTION_MODE_JUMP_OUT, inlined in Execute (0x80354AA4), the name is descriptive
    virtual void Execute();                         // slot 2  0x80354AA4
    virtual void UpdateMotionCallback();            // slot 8  0x80355760
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8035586C
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x803558C8
    virtual bool IsEnableKyoro() const;             // slot 47 0x80355938
    virtual bool IsAboutToAttack();                 // slot 55 0x80355954

    // The names are descriptive.
    void ReadParameter();  // 0x80354910, name descriptive, reads mParamFile
    void StartThrow();   // 0x80354DA4, name descriptive, starts to throw at the target
    void UpdateThrow();  // 0x80354EE4, name descriptive
    void StartJumpOut();     // 0x80355390, name descriptive, starts to jump out of the water to the target

    // Inlined where an action ends; the name is descriptive.
    void FinishAction();

    atn::LH_Binary mParamFile;  // +0x14B0, constructed at 0x80354618, "database/chara/special" CSV file
    int mThrowTimer;            // +0x14B8, frames since the last throw (0x80354CEC)
    int mThrowWaitTime;         // +0x14BC, CSV name
    CharaTask* mThrowTarget;    // +0x14C0, target of the throw (0x80354EC4)
    int mDamageCount;           // +0x14C4, hits in the water since the last jump (0x803558FC)
    int mSwimDamageCount;       // +0x14C8, CSV name
    int mActionWaitTimer;       // +0x14CC, frames until the next action (0x80354CDC)
    int mThrown;                // +0x14D0, has the object been thrown (0x8035517C)
    int mThrowSkillId;          // +0x14D4, CSV name
    atn::Vector3 mJumpEnd;      // +0x14D8, end of the jump (0x803554B0)
    atn::Vector3 mJumpStart;    // +0x14E4, start of the jump (0x80355428)
    int mAppearSkillId;         // +0x14F0, CSV name
    // +0x14F4: tail padding or an unused member
};

#endif  // ENEMYSEALIZERD_H
