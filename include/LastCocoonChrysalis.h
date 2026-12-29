#pragma once
#ifndef LASTCOCOONCHRYSALIS_H
#define LASTCOCOONCHRYSALIS_H

#include "EnemyTask.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"

class CopyRobotTask;
class PlayerTask;

namespace gs {
struct NpcSetPoint;
}

// Resting form of the last cocoon. sizeof 0x14E8 (operator new in SpecialEnemyBase::CreateEnemy), constructor
// 0x80452710, primary vtable 0x8078F500. Numbers behind the offsets are the values set by the constructor.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class LastCocoonChrysalis : public EnemyTask {
public:
    LastCocoonChrysalis(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~LastCocoonChrysalis();                 // slot 0, 0x80452908
    virtual bool Query();                           // slot 1, 0x80452998
    virtual void Execute();                         // slot 2, 0x80452B6C
    virtual void Draw();                            // slot 3, 0x80452F08, empty
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13, 0x80452F0C, empty
    virtual void DamagedSub(AttackInfo& info);      // slot 14, 0x80452F10, empty

private:
    atn::LH_Binary mParamFile;      // +0x14B0: a file of database/chara/special/
    int mUnk14B8;                   // +0x14B8: 0, only set by the constructor
    int mUnk14BC;                   // +0x14BC: 0, only set by the constructor
    int mFrame;                     // +0x14C0, frames since the start, never read
    int mUnk14C4;                   // +0x14C4: 0, only set by the constructor
    int mCopyRobotId;               // +0x14C8: 6, number of the character in mCopyRobot (set by Query)
    CopyRobotTask* mCopyRobot;      // +0x14CC: found by EnemyManager in Query
    int mPlayerId;                  // +0x14D0: 2, number of the character in mPlayerChara (set by Query)
    PlayerTask* mPlayerChara;       // +0x14D4: found by PlayerManager in Query
    int mEnemyId;                   // +0x14D8: 5, number of the character in mEnemy (set by Query)
    EnemyTask* mEnemy;              // +0x14DC: found by EnemyManager in Query
    atn::MindowsScopePtr mMindows;  // +0x14E0: "LastCocoonChrysalis"
    int mDebugDisp;                 // +0x14E4: 0, "DebugDisp"
};

#endif  // LASTCOCOONCHRYSALIS_H
