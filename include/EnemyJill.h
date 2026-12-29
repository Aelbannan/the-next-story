#pragma once
#ifndef ENEMYJILL_H
#define ENEMYJILL_H

#include "EnemyTask.h"
#include "Event/CommonData.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/RenderConfig.h"
#include "atn/Vector3.h"
#include "atn/static_deque.h"
#include "atn/static_vector.h"

class GameCamera;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x17C8 (operator new before 0x805A5E2C). Constructor 0x8032DEA0, destructor 0x803334D0, vtable 0x80788E90.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyJill : public EnemyTask {
public:
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_DEFAULT = 6,
        ACTION_MODE_APPROACH = 7,
        ACTION_MODE_NORMAL_ATTACK = 8,
        ACTION_MODE_HIGH_JUMP_ATTACK = 9,
        ACTION_MODE_MOVE_AWAY = 11,
        ACTION_MODE_SPECIAL_ATTACK = 12,
        ACTION_MODE_TARGET_DEFEATED = 14,  // the target is defeated, CH_SK01B
        ACTION_MODE_CATCH = 15,
        ACTION_MODE_ABSORB = 16,           // absorbs the caught character
        ACTION_MODE_ABSORB_END = 17,       // lets it go
        ACTION_MODE_COLOR_CHANGE = 18,
        ACTION_MODE_NO_FORCE = 20          // only a case of Damaged, never set
    };

    // An event during the battle (the name is descriptive), sizeof 0x10, filled from a text file at 0x8032E6E0.
    struct EventParam {
        int mStartFlag;    // +0x00, local flag number
        int mResultFlag;   // +0x04, local flag number, 1 when the player managed the event
        float mHpRate;     // +0x08, rate of the HP at which the event starts
        int mColMatIndex;  // +0x0C, index for mColMat
    };

    EnemyJill(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyJill() {}                               // slot 0  0x803334D0
    virtual bool Query();                                 // slot 1  0x8032E2D4
    virtual void Execute();                               // slot 2  0x8032E938
    virtual void Draw();                                  // slot 3  0x8032ECB8
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8032EDC4
    virtual void SetDead();                               // slot 15 0x8032EF2C
    virtual int GetOverrideAttackBonus(int kind, const CharaTask* target) const;  // slot 40 0x8032ECBC

    void ReadParameter();              // 0x8032E3DC, name descriptive: reads mParamFile
    void SelectAction();               // 0x8032EF38, name descriptive: chooses the next action
    // 0x8032F0EC, name descriptive: starts an attack that fits the distance; true if near or the action is not 6
    bool StartAttackByDistance();
    bool IsTargetFar();                // 0x8032F204, name descriptive: is the target far away, with nothing between
    bool FindMovePosition();           // 0x8032F314, name descriptive: looks for a place to go to (mBackStepPosition)
    bool IsTargetDefeated();           // 0x8032F608, name descriptive: has the target been defeated
    void PlayNextVoice();              // 0x8032F6A8, name descriptive
    void SelectNextVoice();            // 0x8032F828, name descriptive: chooses the next voice
    bool IsEventAttack();              // 0x8032FBF4, name descriptive: does the attack of the target start an event
    void StartNextEvent();             // 0x8032FD30, name descriptive
    void UpdateWait();                 // 0x8032FDE8, name descriptive: ACTION_MODE_DEFAULT
    void UpdateApproach();             // 0x8032FFF8, name descriptive: ACTION_MODE_APPROACH
    void UpdateAttack();               // 0x80330218, name descriptive: ACTION_MODE_NORMAL_ATTACK
    void UpdateHighJumpAttack();       // 0x80330D74, name descriptive: ACTION_MODE_HIGH_JUMP_ATTACK
    void UpdateMoveAway();             // 0x80331094, name descriptive: ACTION_MODE_MOVE_AWAY
    void UpdateSpecialAttack();        // 0x8033135C, name descriptive: ACTION_MODE_SPECIAL_ATTACK
    void UpdateTargetDefeated();       // 0x803317F4, name descriptive: ACTION_MODE_TARGET_DEFEATED
    void UpdateColorChange();          // 0x80331898, name descriptive: ACTION_MODE_COLOR_CHANGE, changes the colors
    void UpdateCatch();                // 0x80331DAC, name descriptive: ACTION_MODE_CATCH, catches the target
    void UpdateAbsorb();               // 0x803323A0, name descriptive: ACTION_MODE_ABSORB
    void UpdateAbsorbEnd();            // 0x8033250C, name descriptive: ACTION_MODE_ABSORB_END
    void StartDefaultAction();         // 0x80332628, name descriptive: starts ACTION_MODE_DEFAULT
    void StartAttackAction();          // 0x803326C0, name descriptive: starts ACTION_MODE_NORMAL_ATTACK
    void StartHighJump();              // 0x80332B44, name descriptive: starts ACTION_MODE_HIGH_JUMP_ATTACK
    void StartSpecialAttack();         // 0x80332BE0, name descriptive: starts ACTION_MODE_SPECIAL_ATTACK
    void StartTargetDefeated();        // 0x80332F78, name descriptive: starts ACTION_MODE_TARGET_DEFEATED
    void StartCatch();                 // 0x80333024, name descriptive: starts ACTION_MODE_CATCH
    void StartColorChange();           // 0x803333BC, name descriptive: starts ACTION_MODE_COLOR_CHANGE

    // Inlined; the names are descriptive.
    void SetAction(int mode);
    void EndCamera(GameCamera* camera);
    void AddVoice(int voice);
    void SetGuardDown();
    float LerpAngle(float from, float to, float rate);
    void TurnToTarget(float rate);
    void StartNormalAttack();
    void StartAbsorb();
    void EndAbsorb();

    atn::LH_Binary mParamFile;                 // +0x14B0, constructed at 0x8032DED8
    int mUnk14B8;                              // +0x14B8, cleared when an action starts, never read
    int mActionTimer;                          // +0x14BC, frames in the action
    atn::Vector3 mBackStepPosition;            // +0x14C0, place to move away to (0x8032F580)
    int mCameraActive;                         // +0x14CC, the camera follows the high jump attack
    const db::Skill* mNormalAttack;            // +0x14D0, "NormalAttack"
    const db::Skill* mGuardCounter;            // +0x14D4, "GuardCounter"
    const db::Skill* mHighJumpAttack;          // +0x14D8, "HighJumpAttack"
    const db::Skill* mSonicBoom;               // +0x14DC, "SonicBoom"
    const db::Skill* mChaosAttackSkill;        // +0x14E0, "ChaosAttackSkill"
    const db::Skill* mAbsorbHPSkill;           // +0x14E4, "AbsorbHPSkill"
    const db::Skill* mEventDamageSkill;        // +0x14E8, "EventDamageSkillID"
    atn::static_vector<EventParam, 8> mEvent;  // +0x14EC, count and items, 0x8032DF28
    int mEventPlayIndex;                       // +0x1570, debug label "EventPlayIndex"
    int mColMatIndex;                          // +0x1574, index for mColMat, from the last event
    int mLastEventStarted;                     // +0x1578, the last event was started
    int mWaitFrame;                            // +0x157C, debug label "WaitFrame"
    float mAttackChanceFrame;                  // +0x1580, debug label "AttackChanceFrame"
    float mAttackBonusRate;                    // +0x1584, debug label "AttackBonusRate"
    float mGuardBonusRate;                     // +0x1588, debug label "GuardBonusRate"
    atn::MindowsScopePtr mMindows;             // +0x158C, destroyed at 0x80333574
    int mGuardDown;                            // +0x1590, the player guarded a hit: no guard for mGuardDownTimer frames
    int mGuardDownTimer;                       // +0x1594, 0x8032DF4C
    int mCatchNext;                            // +0x1598, the next attack is StartCatch
    int mUnk159C;                              // +0x159C, 0x8032DF54, only set by the constructor
    int mAttackWaitTimer;                      // +0x15A0, frames since the last attack
    int mUnk15A4;                              // +0x15A4, 0x8032DF5C, only set by the constructor
    int mLastAttackMode;                       // +0x15A8, last action that was an attack
    int mStopTalking;                          // +0x15AC, debug label "StopTalking"
    atn::SoundHandle mVoiceHandle;             // +0x15B0, constructed at 0x8032DF68
    atn::static_deque<int, 10> mVoiceQueue;    // +0x15B4, voices to play (indexes for mVoice)
    atn::static_deque<int, 10> mRecentVoices;  // +0x15E4, voices chosen lately
    atn::static_vector<Event::String, 5> mVoice;    // +0x1614, "Voice"
    int mDebugDisp;                           // +0x1654, debug label "DebugDisp"
    int mDebugLog;                            // +0x1658, debug label "DebugLog"
    int mAttackTest;                          // +0x165C, debug label "AttackTest"
    atn::RenderConfig::ColorMatrix mColMat[4];         // +0x1660, "ColMat"
    atn::RenderConfig::ColorMatrix* mCurrentColMat;    // +0x17A0, 0x8032E380
    atn::EfpFile mEv114Efp;                   // +0x17A4, constructed at 0x8032E074
    atn::EffFile mEv107a01Eff;                // +0x17B0, constructed at 0x8032E07C
    int mDamagedCount;                        // +0x17BC, hits taken since the last move away
    int mSwapAttackNext;                      // +0x17C0, use StartSwapAttack for the next attack if possible
    int mStartWithHighJump;                   // +0x17C4, begin with the high jump attack
};

#endif  // ENEMYJILL_H
