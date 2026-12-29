#pragma once
#ifndef EM201ZANGURG_H
#define EM201ZANGURG_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1710 (operator new before 0x805A5640). Constructor 0x80262938, destructor 0x80262C40, vtable 0x80784BF8.
// The string pool of the file ends with the labels "em305", "DebugDisp", "WaitTime" and "AttackFrequicy" of a debug
// folder, see InitMindows.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em201ZanGurg : public EnemyTask {
public:
    // Values of mActionMode from 7 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 7, ACTION_MODE_NORMAL_ATTACK = 8, ACTION_MODE_CHANT = 9, ACTION_MODE_MAGIC_SHOT = 10,
        ACTION_MODE_DAMAGE = 11, ACTION_MODE_COUNTER = 12
    };

    Em201ZanGurg(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em201ZanGurg();                        // slot 0  0x80262C40
    virtual bool Query();                           // slot 1  0x80262CF8
    virtual void Execute();                         // slot 2  0x80262FB4
    virtual void Draw();                            // slot 3  0x8026357C
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80263580
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802639C8

    void ReadParameter(const char* data, unsigned int size);  // 0x80262E6C, name descriptive: reads the parameter file
    void UpdateMove();           // 0x80263CF0, name descriptive: moves
    void UpdateDefaultAction();  // 0x80264024, name descriptive: default action: waits for the next attack
    void UpdateWait();           // 0x802640FC, name descriptive: ACTION_MODE_WAIT: waits between the attacks
    void UpdateAttack();         // 0x8026442C, name descriptive: ACTION_MODE_NORMAL_ATTACK
    void UpdateChant();          // 0x8026474C, name descriptive: ACTION_MODE_CHANT
    void UpdateMagicShot();      // 0x802648CC, name descriptive: ACTION_MODE_MAGIC_SHOT
    void UpdateCounter();        // 0x80264C88, name descriptive: ACTION_MODE_COUNTER

    void InitMindows();  // removed by the linker, see the source

    // Inlined everywhere; the names are descriptive.
    void StartMotion(int motionNo, int loop);
    void SelectAction();
    void StartAttack();                          // ACTION_MODE_NORMAL_ATTACK
    void StartChant();                           // ACTION_MODE_CHANT
    void StartDamage(const atn::Vector3& direction);  // ACTION_MODE_DAMAGE
    void StartCounter(const CharaTask* attacker);  // ACTION_MODE_COUNTER

    atn::LH_Binary mParamFile;          // +0x14B0, constructed at 0x8026296C
    CharaTask* mTarget;                 // +0x14B8, 0x8026298C
    int mUnk14BC;                       // +0x14BC, 0x80262990, only set by the constructor
    int mFrame;                         // +0x14C0, 0x80262994, frames since the start, never read
    int mUnk14C4;                       // +0x14C4, 1 would stop the attacks; nothing sets it
    int mUnk14C8;                       // +0x14C8, 0x8026299C, only set by the constructor
    unsigned char mUnk14CC[0x200];      // +0x14CC, never used
    int mAIType;                        // +0x16CC, "AIType" of the parameter file
    int mCounterCount;                  // +0x16D0, number of counters (0x80264D70)
    int mAttackSkillId;                 // +0x16D4, "AttackSkillId" of the parameter file
    int mMagicSkillId;                  // +0x16D8, "MagicSkillId" of the parameter file
    int mAttackTimer;                   // +0x16DC, frames until the next attack, starts at mWaitTime
    int mWaitTime;                      // +0x16E0, 0x80262E14
    int mAttackFrequicy;                // +0x16E4, 0x80262BE4
    int mWaitEnd;                       // +0x16E8, 1 when the wait is over (0x802640D0)
    atn::Vector3 mMagicTargetPosition;  // +0x16EC, position of the target when the chant ends (0x80264880)
    atn::EfpFile mSk026aEfp;            // +0x16F8, constructed at 0x802629B0
    atn::MindowsScopePtr mMindows;      // +0x1704, destroyed at 0x80262C88
    int mDebugDisp;                     // +0x1708, 0x802629C4; the member after the menu folder,
                                        // as in the sister classes
    // +0x170C: tail padding or an unused member
};

#endif  // EM201ZANGURG_H
