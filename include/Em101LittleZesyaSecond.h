#pragma once
#ifndef EM101LITTLEZESYASECOND_H
#define EM101LITTLEZESYASECOND_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1558 (operator new before 0x805A6034). Constructor 0x8025FE60, destructor 0x80262840, vtable 0x80784AC8.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em101LittleZesyaSecond : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_LIGHT_SWORD = 6, ACTION_MODE_EXPLODE = 7, ACTION_MODE_WARP = 8, ACTION_MODE_APPEAR = 9,
        ACTION_MODE_WARP_SLASH = 10, ACTION_MODE_CHARGE_SLASH = 11, ACTION_MODE_SHOCK_WAVE = 12
    };

    Em101LittleZesyaSecond(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em101LittleZesyaSecond() {}                  // slot 0  0x80262840
    virtual bool Query();                                 // slot 1  0x80260218
    virtual void Execute();                               // slot 2  0x802604E0
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80260EBC
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80260F88
    // slot 17 0x802626E4
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual int GetOverrideAttackBonus(int kind, const CharaTask* target) const;  // slot 40 0x802627E8

    // Methods, by address. The names are descriptive.
    void ReadParameter();  // 0x80260324, name descriptive: reads the parameter file
    void SelectAction();  // 0x80261078, name descriptive: selects the next action
    void UpdateWait();          // 0x80261948, name descriptive: waits on guard, starts the guard counter
    void UpdateLightSword();  // 0x80261A50, name descriptive: ACTION_MODE_LIGHT_SWORD
    // 0x80261DC0, name descriptive: ACTION_MODE_CHARGE_SLASH: charged slash with its own camera
    void UpdateChargeSlash();
    void StartDefeat();  // 0x802620A8, name descriptive: defeated: starts ACTION_MODE_DEAD
    // 0x802621D4, name descriptive: position and direction to appear at
    void GetAppearPosition(atn::Vector3& position, float& angle);

    atn::LH_Binary mParamFile;      // +0x14B0, constructed at 0x8025FE98
    CharaTask* mTarget;             // +0x14B8, target, copied from mAIData every frame
    int mActionTimer;               // +0x14BC, frames since the start of the action
    int mUnk14C0;                   // +0x14C0, 0x8025FEC4, only set by the constructor
    int mActionState;               // +0x14C4, step of the action
    const db::Skill* mNormalAttack;  // +0x14C8, "NormalAttackID"
    int mAttackCount;                   // +0x14CC, attacks since the last special action
    int mAttackCountMax;                // +0x14D0, special action after more than this number of attacks
    int mAttackWaitTime;                // +0x14D4, frames to wait before an attack
    int mWarpWaitTime;                  // +0x14D8, frames to wait before a warp
    unsigned char mUnk14DC[0xC];        // +0x14DC, never used
    int mWarpToTarget;                  // +0x14E8, 1 = appear near the target, 0 = far from it
    atn::Vector3 mWarpPosition;         // +0x14EC, position after the warp
    float mWarpRotationY;               // +0x14F8, rotation after the warp
    atn::Vector3 mWarpCenterPoint;      // +0x14FC, "WarpCenterPoint"
    atn::Vector3 mActionStartPosition;  // +0x1508, position at the start of ACTION_MODE_CHARGE_SLASH
    atn::Vector3 mDefeatPosition;       // +0x1514, position while it is defeated
    atn::EfpFile mBs007aEfp;            // +0x1520, ef_bs007a
    atn::EfpFile mSc019aEfp;            // +0x152C, ef_sc019a
    atn::EfpFile mSk030b2Efp;           // +0x1538, ef_sk030b2
    float mActionMotionFrame;           // +0x1544, motion frame of ACTION_MODE_WARP_SLASH
    int mDamagedCount;                  // +0x1548, hits taken
    int mCameraActive;                  // +0x154C, 1 while the camera shows ACTION_MODE_CHARGE_SLASH
    atn::MindowsScopePtr mMindows;      // +0x1550, destroyed at 0x80262888
    int mDebugDisp;                     // +0x1554, debug label "DebugDisp"

private:
    // Inlined at every use; the names are descriptive.
    void ResetAction();
    void EndCamera(GameTask* game);
    void UpdateShockWave();  // ACTION_MODE_SHOCK_WAVE
    void StartAttack();  // ACTION_MODE_ATTACK
    void PlayEfp(const atn::EfpFile& efp, int group);
    void UpdateDead();
};

#endif  // EM101LITTLEZESYASECOND_H
