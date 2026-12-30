#pragma once
#ifndef EM305VAMPIREMP_H
#define EM305VAMPIREMP_H

#include "Em305Vampire.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1630 (operator new before 0x805A61A0). Constructor 0x802EC670, destructor 0x802EC950, vtable 0x80787568.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em305VampireMp : public Em305Vampire {
public:
    // What slot 66 sends and slot 67 receives. The type name is descriptive.
    struct VampireSyncState : SyncState {
        short mWeakenType;                 // +0x08
        signed char mSilverArrowHitCount;  // +0x0A, mSilverArrowHitCount
        signed char mVampireActionState;   // +0x0B, mActionState
        int mWeakenTimer;                  // +0x0C, mWeakenTimer
    };

    Em305VampireMp(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em305VampireMp();                          // slot 0  0x802EC950
    virtual bool Query();                               // slot 1  0x802EC9A8
    virtual void Execute();                             // slot 2  0x802ED3F0
    virtual void Draw();                                // slot 3  0x802EDB34
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x802EDDA0
    virtual void DamagedSub(AttackInfo& info);          // slot 14 0x802EDED0
    virtual void StartIdle();                           // slot 61 0x802ED82C
    virtual void SetActionMode(int mode);               // slot 62 0x802EDA18
    virtual void UpdateActionMode();                    // slot 63 0x802ED830
    virtual void UpdateAction() {}                      // slot 64 0x802EE600
    virtual void GetSyncState(SyncState* state);        // slot 66 0x802EDFB0
    virtual void SetSyncState(const SyncState* state);  // slot 67 0x802EDFE4
    virtual const char* GetSyncLayout() const { return "w2 h1 b2 w1"; }
    virtual void SelectAction();                        // slot 69 0x802EE20C

    // One skill for each range of the hit points (0x802ED574): from 80 %, from 50 % and below.
    const db::Skill* mTackleSkills[3];   // +0x1608, "tackle_skill" line (0x802ED2E0)
    const db::Skill* mRollingSkills[3];  // +0x1614, "rolling_skill" line (0x802ED324)
    const db::Skill* mShineSkills[3];    // +0x1620, "shine_skill" line (0x802ED368)
    int mSlowTimer;                      // +0x162C, the enemy is slower while it runs (0x802ED560); nothing sets it
};

#endif  // EM305VAMPIREMP_H
