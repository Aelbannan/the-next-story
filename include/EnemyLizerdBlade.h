#pragma once
#ifndef ENEMYLIZERDBLADE_H
#define ENEMYLIZERDBLADE_H

#include "EnemyTask.h"
#include "atn/LH_Binary.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x14F8 (operator new before 0x805A61D4). Constructor 0x803335C4, destructor 0x80334ACC, vtable 0x80788FC0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyLizerdBlade : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_PRESS = 6, ACTION_MODE_TACKLE = 7 };

    EnemyLizerdBlade(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyLizerdBlade() {}                  // slot 0  0x80334ACC
    virtual bool Query();                           // slot 1  0x8033385C
    virtual void Execute();                         // slot 2  0x80333A6C
    virtual void ControlMotion();                   // slot 7  0x803349D8
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x803349EC
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x80334A64
    virtual bool IsEnableKyoro() const;             // slot 47 0x80334AB0

    // The names are descriptive.
    void ReadParameter();  // 0x803338D8, name descriptive, reads mParamFile
    void StartTackle();  // 0x80333C40, name descriptive
    void UpdateTackle();  // 0x80333D68, name descriptive
    void StartPress();   // 0x803342EC, name descriptive
    void UpdatePress();  // 0x80334460, name descriptive, the press: a jump onto the target

    // Inlined where an action ends; the name is descriptive.
    void FinishAction();

    atn::LH_Binary mParamFile;  // +0x14B0, constructed at 0x803335FC, "database/chara/special" CSV file
    int mActionState;           // +0x14B8, step of the action (0x80333DAC)
    int mPressTimer;            // +0x14BC, frames since the last press (0x80333BB0)
    int mPressWaitTime;         // +0x14C0, CSV name
    int mPressSkillId;          // +0x14C4, CSV name
    int mTackleTimer;           // +0x14C8, frames since the last tackle (0x80333BB8)
    int mTackleWaitTime;        // +0x14CC, CSV name
    int mTackleSkillId;         // +0x14D0, CSV name
    float mTackleFrame;         // +0x14D4, time since the tackle started (0x80334090)
    CharaTask* mTarget;         // +0x14D8, target of the action (0x80333D40)
    atn::Vector3 mJumpStart;    // +0x14DC, start of the jump (0x80334774)
    atn::Vector3 mJumpEnd;      // +0x14E8, end of the jump (0x803347D8)
    // +0x14F4: tail padding or an unused member
};

#endif  // ENEMYLIZERDBLADE_H
