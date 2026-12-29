#pragma once
#ifndef EM002_02SKELTONKING_H
#define EM002_02SKELTONKING_H

#include "EnemyTask.h"
#include "atn/ColliSphere.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1508 (operator new before 0x805A6104). Constructor 0x80248E88, destructor 0x80249F98, vtable 0x80783F78.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em002_02SkeltonKing : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_APPROACH_ENEMY = 6, ACTION_MODE_THROW_ENEMY = 7 };

    Em002_02SkeltonKing(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em002_02SkeltonKing();                 // slot 0  0x80249F98
    virtual bool Query();                           // slot 1  0x80248F08
    virtual void Execute();                         // slot 2  0x80249004
    virtual void UpdateCollision();                 // slot 6  0x80249D40
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80249C14

    // The names are descriptive.
    CharaTask* FindEnemyToThrow();  // 0x80249224, name descriptive: looks for the nearest enemy that can be thrown
    void UpdateApproachEnemy();  // 0x80249394, name descriptive: ACTION_MODE_APPROACH_ENEMY, walks to mThrowEnemy
    void UpdateThrowEnemy();  // 0x80249588, name descriptive: ACTION_MODE_THROW_ENEMY, throws mThrowEnemy at the target

    atn::ColliSphere mKingColliSphere;  // +0x14B0, constructed at 0x80248EC0
    CharaTask* mThrowEnemy;             // +0x14FC, enemy to throw
    CharaTask* mUnreachedEnemy;         // +0x1500, enemy that was not reached in time (0x80249500)
    int mApproachTimer;                 // +0x1504, frames spent in ACTION_MODE_APPROACH_ENEMY
};

#endif  // EM002_02SKELTONKING_H
