#pragma once
#ifndef LASTCOCOONEGG_H
#define LASTCOCOONEGG_H

#include "EnemyTask.h"
#include "GameCamera.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Model.h"
#include "atn/RenderConfig.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// Egg form of the last cocoon. sizeof 0x2A50 (operator new in SpecialEnemyBase::CreateEnemy), constructor 0x80452F14,
// primary vtable 0x8078F630. Numbers behind the offsets are the values set by the constructor.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class LastCocoonEgg : public EnemyTask {
public:
    // Values of mCatchState. Names from the functions UpdateCatchStart, UpdateCatchHold and UpdateCatchThrow.
    enum { CATCH_NONE = 0, CATCH_START = 1, CATCH_HOLD = 2, CATCH_THROW = 3 };
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_EXPLOSION = 6,     // explosion at the place of the target, SKILL_ID_LAST_COCOON_MIND_NOISE
        ACTION_MODE_SHOOT_ALL = 7,     // shots at all players and around, SKILL_ID_LAST_COCOON_NEEDLE
        ACTION_MODE_SHIELD_BREAK = 8   // "Shield Break!!"
    };

    LastCocoonEgg(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~LastCocoonEgg();                             // slot 0, 0x80453570
    virtual bool Query();                                 // slot 1, 0x8045374C
    virtual void Execute();                               // slot 2, 0x804541A0
    virtual void Draw();                                  // slot 3, 0x8045456C
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13, 0x804549E8
    virtual void DamagedSub(AttackInfo& info);            // slot 14, 0x804549F8
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23, 0x80454D08

private:
    // State of a player, sizeof 0x18.
    struct PlayerState {
        CharaTask* mChara;  // +0x00
        float mBulletCount;  // +0x04: bullets that stick in it, from CountHitBullets
        int mFrame;         // +0x08: frames with bullets
        int mHitCount;      // +0x0C: hits on the egg
        int mWasPsycho;     // +0x10: was COND_PSYCHO set in the last frame
        int mFlagId;        // +0x14: local flag that is set when COND_PSYCHO starts
    };

    // HP on their way from a player to the egg. Constructor 0x804533A8, sizeof 0x5C.
    struct DrainEffect {
        DrainEffect() : mUsed(0) {}

        int mUsed;                // +0x00
        atn::Vector3 mPosition;   // +0x04
        float mAmount;            // +0x10
        atn::Vector3 mStart;      // +0x14
        atn::Vector3 mTarget;     // +0x20
        atn::Matrix3x4 mMatrix;   // +0x2C
    };

    // Settings for the screen, constructor 0x804533E4, sizeof 0xD0.
    struct ScreenEffect {
        atn::RenderConfig::Bloom mBloom;        // +0x00
        atn::RenderConfig::ColorMatrix mColor;  // +0x80
    };

    // Inlined helpers; the names are descriptive.
    void ResetAction(int action);
    void EndAction();
    void SetCatchMotion(int motionNo, float blend, int loop, float speed);
    void SetCaughtChara(CharaTask* chara);
    void ReleaseChara();
    void PlayGuardEffect();
    DrainEffect* FindUnusedDrain();
    atn::Vector3 GetCenter() const;

    // The names are descriptive. Functions of an action are called while mActionMode has that number.
    void UpdateIvyModel();                      // 0x80454D4C, name descriptive: updates mIvyModel
    void UpdateMove();                          // 0x80454F08, name descriptive: moves the model
    void UpdateLightColor();                    // 0x8045531C, name descriptive
    void UpdateDrain();                         // 0x80455638, name descriptive: takes HP from the players
    void StartShieldEffect();                   // 0x80455D80, name descriptive
    void SelectTarget();                        // 0x80455E20, name descriptive: chooses the target
    void StartNextAction();                     // 0x80455F2C, name descriptive
    void UpdateFilter();                        // inlined in Draw, the name is descriptive
    void UpdateColliCapsule();                  // 0x804560A4, name descriptive: updates the collision
    void UpdateDefaultAction();                 // 0x8045617C, name descriptive: other actions
    void UpdateExplosion();                     // 0x80456194, name descriptive: ACTION_MODE_EXPLOSION
    void UpdateShootAll();                      // 0x804562E4, name descriptive: ACTION_MODE_SHOOT_ALL
    void UpdateShieldBreak();                   // 0x80456DB8, name descriptive: ACTION_MODE_SHIELD_BREAK
    void StartExplosion(CharaTask* target);     // 0x80456E1C, name descriptive: starts ACTION_MODE_EXPLOSION
    void StartShootAll();                       // 0x80456F04, name descriptive: starts ACTION_MODE_SHOOT_ALL
    void StartShieldBreak();                    // 0x80456F94, name descriptive: starts ACTION_MODE_SHIELD_BREAK
    void CatchChara(CharaTask* chara);          // 0x804570F4, name descriptive: catches a character
    void UpdateCatchStart();                    // 0x804576D4, name descriptive: step 1 of the catching
    void UpdateCatchHold();                     // 0x80457C48, name descriptive: step 2
    void UpdateCatchThrow();                    // 0x80457E98, name descriptive: step 3
    void CreateMindows();                       // 0x8045817C, name descriptive: debug menu

    atn::LH_Binary mParamFile;      // +0x14B0: a file of database/chara/special/
    CharaTask* mTarget;             // +0x14B8: 0, target
    int mActionState;               // +0x14BC: 0, state of the current action
    int mActionTimer;               // +0x14C0: 0, counter of the current action
    int mUnk14C4;                   // +0x14C4: 0, only set by the constructor
    int mFloatTimer;                // +0x14C8: 0, counter of the movement up and down
    int mIsFloating;                // +0x14CC: 1, does it move up and down
    float mModelScale;              // +0x14D0: 1, scale
    float mScaleSpeed;              // +0x14D4: 0.05, speed of the scaling
    float mLightPhase;              // +0x14D8: 0, phase of the light
    float mLightSpeed;              // +0x14DC: 1, speed of the light
    int mLightOn;                   // +0x14E0: 0, is the light on
    int mCatchState;                // +0x14E4: CATCH_, step of the catching
    int mCatchTimer;                // +0x14E8: counter of the catching
    atn::Model mIvyModel;           // +0x14EC: em314_00_bs00.model
    atn::Matrix3x4 mIvyMatrix;      // +0x18BC: matrix of that model
    atn::Vector3 mIvyPosition;      // +0x18EC: 0, position of that model
    atn::Vector3 mIvyRotation;      // +0x18F8: 0, rotation of that model
    atn::Matrix3x4* mCatchPointMatrix;  // +0x1904: 0, node "catch_point"
    CharaTask* mCaughtChara;        // +0x1908: 0, character that is caught
    CharaTask* mLastCaughtChara;    // +0x190C: 0, character that was caught last
    int mLastCaughtTimer;           // +0x1910: 0, frames until mLastCaughtChara is cleared
    atn::Vector3 mIvyGoalPosition;  // +0x1914: 0, the model moves to this position
    int mShieldEffectOn;            // +0x1920: 0, is the effect of the shield started
    int mShieldHitsLeft;            // +0x1924: 30, hits until the shield breaks
    atn::EfpFile mBs039aEfp;        // +0x1928: ef_bs039a.efp
    atn::EfpFile mBs039dEfp;        // +0x1934: ef_bs039d.efp
    atn::EfpFile mBs039eEfp;        // +0x1940: ef_bs039e.efp
    int mExplosionCount;            // +0x194C: 2, explosions since the last ACTION_MODE_SHOOT_ALL
    atn::EfpFile mBs040aEfp;        // +0x1950: ef_bs040a.efp
    atn::EfpFile mBs040cEfp;        // +0x195C: ef_bs040c.efp
    atn::Vector3 mExplodePosition;  // +0x1968: position of the explosion
    atn::Vector3 mExplodeRotation;  // +0x1974: rotation of the explosion
    int mShieldBroken;              // +0x1980: 0, is the shield broken
    int mUnk1984;                   // +0x1984: 0, only set by the constructor
    atn::EfpFile mBs034cEfp;        // +0x1988: ef_bs034c.efp
    atn::EffFile mBs034b01Eff;      // +0x1994: ef_bs034b_01.eff
    std::vector<PlayerState> mPlayerStates;  // +0x19A0
    DrainEffect mDrainEffects[32];      // +0x19AC
    atn::EfpFile mBs045aEfp;            // +0x252C: ef_bs045a.efp
    atn::EfpFile mBs045eEfp;            // +0x2538: ef_bs045e.efp
    int mUnk2544;                       // +0x2544, never used
    GameCamera::Shake mShake;           // +0x2548
    int mScreenEffectIndex;             // +0x2558: 0, index in mScreenEffects
    float mScreenEffectRate;            // +0x255C: 0.1
    ScreenEffect mDefaultScreenEffect;  // +0x2560: settings of the game
    ScreenEffect mCurrentScreenEffect;  // +0x2630: current settings
    ScreenEffect mScreenEffects[4];     // +0x2700: targets of the current settings
    atn::MindowsScopePtr mMindows;      // +0x2A40
    int mDebugDisp;                     // +0x2A44: 0
    float mThrowPower;                  // +0x2A48: 40
    int mGrowScaling;                   // +0x2A4C: 1
};

#endif  // LASTCOCOONEGG_H
