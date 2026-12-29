#pragma once
#ifndef ENEMYTASK_H
#define ENEMYTASK_H

#include "BattleCharaTask.h"

namespace gs {
struct NpcSetPoint;
}

// Base of every enemy. sizeof 0x14B0 (operator new at 0x8035B594); mNext is its only member, so the members
// of a derived class start at 0x14B0. Constructor 0x8035B694, destructor 0x8035B78C, vtable 0x80789A08.
class EnemyTask : public BattleCharaTask {
public:
    EnemyTask(atn::Task* parent, int charaId);

    virtual ~EnemyTask();                                                  // slot 0  0x8035B78C
    virtual int GetAttackedSpecialType(CharaTask* attacker);               // slot 24 0x8035B8B0
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x8035BBCC
    virtual int IsLookTarget() { return 0; }                               // slot 59 0x80180594, new, name descriptive

    // Creates the enemy class for the character id of the point, or a plain EnemyTask if there is none
    // or if isPlain is not 0.
    static EnemyTask* SetTask(atn::Task* parent, const gs::NpcSetPoint* point, int isPlain);  // 0x8035B534

    void LinkTail(EnemyTask* task);  // 0x8035B808
    void Unlink(EnemyTask* task);    // 0x8035B824
    EnemyTask* GetNext() { return mNext; }
    EnemyTask* GetPrev();            // 0x8035B854, the last task for the first one; the name is descriptive

    EnemyTask* mNext;  // +0x14AC
};

#endif  // ENEMYTASK_H
