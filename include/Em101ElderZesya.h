#pragma once
#ifndef EM101ELDERZESYA_H
#define EM101ELDERZESYA_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/ColliObject.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleVector.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

class Em101LittleZesya;

// sizeof 0x1710 (operator new before 0x805A5DC4). Constructor 0x802558B0, destructor 0x80256014, vtable 0x807846A0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em101ElderZesya : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6,
        ACTION_MODE_LIGHT_SWORD = 7,       // UpdateLightSword, like 8 and 15; none of them is set here
        ACTION_MODE_LIGHT_SWORD_8 = 8,
        ACTION_MODE_HIGH_JUMP_ATTACK = 9,
        ACTION_MODE_CHANT = 10,
        ACTION_MODE_THUNDER = 11,
        ACTION_MODE_WARP = 12,
        ACTION_MODE_APPEAR = 13,           // AppearAtNextPoint
        ACTION_MODE_BARRIER = 14,
        ACTION_MODE_LIGHT_SWORD_15 = 15,
        ACTION_MODE_CONTROL = 16           // only ControlAction, never set
    };
    // Three walls around one place, sizeof 0x30. Its address is the owner given to the EffectManager.
    struct Barrier {
        // Values of mState. Also the row of mObjects that is active. Names descriptive.
        enum { STATE_ACTIVE = 0, STATE_GONE = 2 };
        Barrier() : mState(STATE_GONE), mElement(db::SkillBase::ELEMENT_FIRE) {
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    mObjects[i][j] = 0;
                }
            }
            mPoint = 0;
        }
        ~Barrier() {
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    if (mObjects[i][j] != 0) {
                        delete mObjects[i][j];
                        mObjects[i][j] = 0;
                    }
                }
            }
        }

        int mState;                        // +0x00, STATE_, index of the active row of mObjects
        int mElement;                      // +0x04, db::SkillBase::ELEMENT_, index in mAttributes and mBarrierColor
        atn::ColliObject* mObjects[3][3];  // +0x08, owned; one row for each state, left out for state 2
        const gs::WarpPoint* mPoint;    // +0x2C
    };

    // Place where the magic is chanted, sizeof 0x34. Constructor 0x80255F2C, destructor 0x80255F68.
    struct ChantPoint {
        const gs::WarpPoint* mPoint;  // +0x00
        Barrier mBarrier;                // +0x04
    };

    Em101ElderZesya(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em101ElderZesya();                           // slot 0  0x80256014
    virtual bool Query();                                 // slot 1  0x802561C4
    virtual void Execute();                               // slot 2  0x80256C04
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80259604
    // slot 17 0x80257A94
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual void InitDamageSphere();                      // slot 18 0x80257B50
    virtual void UpdateDamageSphere();                    // slot 19 0x80258368
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x80257A14

    // Methods, by address. The names are descriptive.
    void ReadParameter();         // 0x80256384, name descriptive: reads the parameter file
    void SelectAction();          // 0x80258574, name descriptive: selects the next action
    // 0x80258A50, name descriptive: ACTION_MODE_LIGHT_SWORD, ACTION_MODE_LIGHT_SWORD_8 and ACTION_MODE_LIGHT_SWORD_15
    void UpdateLightSword();
    void UpdateThunder();         // 0x80258F1C, name descriptive: ACTION_MODE_THUNDER
    void UpdateHighJumpAttack();  // 0x8025922C, name descriptive: ACTION_MODE_HIGH_JUMP_ATTACK
    void AppearAtNextPoint();     // 0x8025941C, name descriptive: starts ACTION_MODE_APPEAR: appears at the next point
    void FindHighJumpPosition();  // 0x802598DC, name descriptive: looks for the destination of the high jump attack
    void SetBarrierState(int index, int state);  // 0x80259AB4, name descriptive: changes the state of a barrier

    // Inlined at 0x8025DA0C, the name is descriptive.
    bool HasLeftFirstChantPoint() const { return mAtFirstChantPoint == 0; }

    int mQueryStep;                                        // +0x14B0
    atn::LH_Binary mParamFile;                             // +0x14B4, constructed at 0x802558F0
    atn::SimpleVector<atn::Vector3> mHighJumpAttackPoint;  // +0x14BC, "HighJumpAttackPointID"
    int mActionTimer;                                      // +0x14C8, frames since the start of the action
    int mBossActPhase;                                     // +0x14CC, debug label "bossActPhase_"
    int mUnk14D0;                                          // +0x14D0, 0x80255934, only cleared
    int mActionStopped;                                    // +0x14D4, 1 while the actions are stopped
    atn::Vector3 mStopPosition;                            // +0x14D8, position when they were stopped
    atn::Vector3 mStopRotation;                            // +0x14E4, rotation when they were stopped
    int mPhaseDamage;                                      // +0x14F0, damage since the last change of the phase
    int mGoNextChantPoint;                                 // +0x14F4, 1: go to the next chant point
    int mStartPhase2;                                      // +0x14F8, 1: much damage, start phase 2
    int mComboWaitTime;                                    // +0x14FC, debug label "ComboWaitTime"
    const db::Skill* mNormalAttack;                        // +0x1500, "NormalAttackID"
    const db::Skill* mFlare;                               // +0x1504, "FlareID"
    const db::Skill* mFlarelus;                            // +0x1508, "FlarelusID"
    const db::Skill* mLightSword;                          // +0x150C, "LightSwordID"
    const db::Skill* mHighJumpAttack;                      // +0x1510, "HighJumpAttackID"
    const db::Skill* mHeal;                                // +0x1514, "HealID"
    const db::Skill* mThunder;                             // +0x1518, "ThunderID"
    ChantPoint mChantPoint[4];                             // +0x151C, "ChantPoint"
    int mBarrierTimer;                                     // +0x15EC, frames since the start of mBarrierAppearing or
                                                           // mBarrierBreaking
    int mBarrierAppearing;                                 // +0x15F0, 1 while a barrier appears
    int mBarrierBreaking;                                  // +0x15F4, 1 while a barrier breaks
    atn::EfpFile mBs007aEfp;                               // +0x15F8, ef_bs007a
    atn::EfpFile mBs066eEfp;                               // +0x1604, ef_bs066e
    atn::EfpFile mBs066cEfp;                               // +0x1610, ef_bs066c
    atn::EfpFile mSk053aEfp;                               // +0x161C, ef_sk053a
    atn::EfpFile mSk053bEfp;                               // +0x1628, ef_sk053b
    atn::EfpFile mSk053cEfp;                               // +0x1634, ef_sk053c
    atn::EfpFile mSk054dEfp;                               // +0x1640, ef_sk054d
    int mCameraActive;                                     // +0x164C, 1 while the camera looks at mCameraTarget
    int mCameraRequest;                                    // +0x1650, 1: the camera shall look at mCameraTarget
    atn::Vector3 mCameraTarget;                            // +0x1654, 0x80256E58
    int mUnk1660;                                          // +0x1660, 0x80255AA4, only cleared
    unsigned char mUnk1664[0x4];                           // +0x1664, never used
    atn::Vector3 mRiseStartPosition;                       // +0x1668, position at the start of the chant
    atn::Vector3 mThunderPosition;                         // +0x1674
    int mChantPointIndex;                                  // +0x1680, index in mChantPoint
    atn::Vector3 mWarpPosition;                            // +0x1684, position after the warp
    float mWarpRotationY;                                  // +0x1690, rotation after the warp
    atn::Vector3 mHighJumpAttackGoal;                      // +0x1694, destination of the high jump attack
    Em101LittleZesya* mLittle;                             // +0x16A0, "LittleID"
    int mFrame;                                            // +0x16A4, frames since the start, never read
    int mStopTimer;                                        // +0x16A8, frames until the actions are stopped
    int mAtFirstChantPoint;                                // +0x16AC, 1 until it goes to another point for the chant
    int mWaitFrame;                                        // +0x16B0, debug label "WaitFrame"
    float mAttackChanceFrame;                              // +0x16B4, debug label "AttackChanceFrame"
    atn::MindowsScopePtr mMindows;                         // +0x16B8, destroyed at 0x8025605C
    int mDebugDisp;                                        // +0x16BC, debug label "DebugDisp"
    atn::Color mBarrierColor[5];                           // +0x16C0, debug labels "FireBarrier", "IceBarrier", none,
                                                           //          "ForestBarrier" and "HolyBarrier"

private:
    // Inlined at every use; the names are descriptive.
    void ResetAction();
    void EndCamera(GameCamera* camera);
    void StartWarp();     // ACTION_MODE_WARP
    void StartBarrier();   // ACTION_MODE_BARRIER
    void StartHighJump();  // ACTION_MODE_HIGH_JUMP_ATTACK
    void StartChant();    // ACTION_MODE_CHANT
    const gs::WarpPoint* GetChantPoint() const;
    void GetWarpPosition(atn::Vector3& position, float& angle) const;
};

#endif  // EM101ELDERZESYA_H
