#pragma once
#ifndef NP131LIVINGARMOR_H
#define NP131LIVINGARMOR_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"

class GimmickCommon;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1500 (operator new in SpecialEnemyBase::CreateEnemy). Constructor 0x80546004, vtable 0x80794608.
// The names of the members are descriptive, unless a comment says something else.
class Np131LivingArmor : public EnemyTask {
public:
    // Values of mExplodeState. Names descriptive.
    enum { EXPLODE_NONE = 0, EXPLODE_COUNTDOWN = 1, EXPLODE_EXPLODED = 2 };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_FLY_TO_GIMMICK = 6, ACTION_MODE_GIMMICK_ACTION = 7 };

    Np131LivingArmor(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Np131LivingArmor();                    // slot 0  0x805460D0
    virtual bool Query();                           // slot 1  0x8054616C
    virtual void Execute();                         // slot 2  0x8054622C
    virtual void Draw();                            // slot 3  0x805469D4
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x805473E0
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x80547468
    virtual void DrawCountDownUI(GameUI* ui);       // slot 46 0x80546A4C

    // 0x8054770C, name descriptive: plays the effect of the gimmick, called by chr::ControlGmkBreakArmor
    void PlayGimmickEffect(const GimmickCommon* gimmick);

private:
    void ControlGimmickAction();  // inlined, the name is descriptive
    void PlayStartEffect();  // inlined at 0x805468C0
    void UpdateFlyToGimmick();  // 0x80546B88, name descriptive: ACTION_MODE_FLY_TO_GIMMICK, flies to the gimmick
    void UpdateNearGimmick();  // 0x8054746C, name descriptive: lets the player use the nearest gimmick

    int mUnk14B0;                   // +0x14B0, only set by the constructor
    int mUnk14B4;                   // +0x14B4, only cleared
    atn::EffFile mStartEff;         // +0x14B8, "ef_uc069.eff"
    atn::EffFile mFlyEff;           // +0x14C4, "gm005_009a_01.eff"
    atn::EfpFile mGimmickEfp;       // +0x14D0, "ef_uc068.efp"
    GimmickCommon* mActionGimmick;  // +0x14DC, gimmick used by the action (0x80546F18)
    int mExplodeState;              // +0x14E0, EXPLODE_
    int mUnk14E4;                   // +0x14E4, never read
    int mCountDownFrame;            // +0x14E8, frames of the count down, 60 at the end
    float mRestoreHP;               // +0x14EC, HP after it has come back
    int mFlyFrame;                  // +0x14F0, frames in the air
    unsigned char mUnk14F4[4];      // +0x14F4, never used
    int mWasPlayerHide;             // +0x14F8, mHide of the player in the last frame
    int mWasGimmickUsable;          // +0x14FC, the gimmick could be used in the last frame
};

#endif  // NP131LIVINGARMOR_H
