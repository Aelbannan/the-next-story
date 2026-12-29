#pragma once
#ifndef EM201ZANGURGFINAL_H
#define EM201ZANGURGFINAL_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/ModelBase.h"
#include "atn/Vector3.h"

namespace db {
struct Skill;
}

namespace gs {
struct NpcSetPoint;
}

class PlayerTask;
struct ArmsParam;

// sizeof 0x1698 (operator new before 0x805A6068). Constructor 0x80264DB4, destructor 0x802652F4, vtable 0x80784DD8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em201ZanGurgFinal : public EnemyTask {
public:
    // Values of mSwordState. Names descriptive.
    enum { SWORD_STATE_THROWN = 0, SWORD_STATE_FALLS = 1, SWORD_STATE_ON_GROUND = 2, SWORD_STATE_HELD_BY_LEADER = 3 };
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_DEFAULT = 6,
        ACTION_MODE_GUARD = 7,           // for mGuardTime
        ACTION_MODE_NORMAL_ATTACK = 8,   // SKILL_ID_LAST_ZANGURG_MELEE
        ACTION_MODE_SHOT = 9,
        ACTION_MODE_COMBO = 10,          // three hits, SKILL_ID_LAST_ZANGURG_COMBO_1 to 3
        ACTION_MODE_SHIELD_ATTACK = 11,  // with the left hand, SKILL_ID_LAST_ZANGURG_SHIELD
        ACTION_MODE_HOMING_SHOTS = 12,   // explosion and shots at all, SKILL_ID_LAST_ZANGURG_BURST
        ACTION_MODE_CATCH = 13,
        ACTION_MODE_CATCH_LEADER = 14,
        ACTION_MODE_RUSH = 15,
        ACTION_MODE_ENCHANT_SWORD = 16,  // the sword makes explosions for mExplosionTime
        ACTION_MODE_WARP = 17,
        ACTION_MODE_AFTER_WARP = 18,
        ACTION_MODE_COUNTER = 19,
        ACTION_MODE_DEFEATED = 20,       // stands after the first sequence
        ACTION_MODE_DEATH = 21,
        ACTION_MODE_DROP_SWORD = 22,     // after a hit of SKILL_ID_GUARD_COUNTER
        ACTION_MODE_PICK_UP_SWORD = 23,
        ACTION_MODE_THROW_SWORD = 24,
        ACTION_MODE_WARP_ATTACK = 25     // beside the target, SKILL_ID_LAST_ZANGURG_GROUND
    };

    Em201ZanGurgFinal(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em201ZanGurgFinal();                         // slot 0  0x802652F4
    virtual bool Query();                                 // slot 1  0x802655A8
    virtual void Execute();                               // slot 2  0x80265B00
    virtual void Draw();                                  // slot 3  0x8026618C
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80266254
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80266A24
    // slot 17 0x8026FBB8
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual void SetComboParam(CharaTask* attacker);      // slot 21 0x80267C0C
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x80267B60
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x80267B88
    virtual void PlayModelEfp();                          // slot 36 0x80267CB4
    virtual void StopModelEfp(unsigned int stop);         // slot 37 0x80267E7C
    virtual bool IsAboutToAttack();                       // slot 55 0x8026FBD4

    void ReadParameter();                   // 0x8026580C, name descriptive: reads the parameter file
    void SelectTarget();                    // 0x80266FC4, name descriptive: chooses the target
    void UpdateMove();                      // 0x80267134, name descriptive: moves
    void SelectAttack();                    // 0x802676BC, name descriptive: chooses the next attack
    void UpdateDefaultAction();             // 0x80267F88, name descriptive: default action: walks to the target
    void UpdateGuard();                     // 0x802682C4, name descriptive: ACTION_MODE_GUARD
    void UpdateNormalAttack();              // 0x802684C0, name descriptive: ACTION_MODE_NORMAL_ATTACK
    void UpdateShot();                      // 0x8026860C, name descriptive: ACTION_MODE_SHOT: throws two shots
    void UpdateCombo();                     // 0x80268CB4, name descriptive: ACTION_MODE_COMBO
    void UpdateShieldAttack();              // 0x80269168, name descriptive: ACTION_MODE_SHIELD_ATTACK
    void UpdateHomingShots();               // 0x802692B4, name descriptive: ACTION_MODE_HOMING_SHOTS
    void UpdateCatch();                     // 0x802696F8, name descriptive: ACTION_MODE_CATCH: catches a character
    void UpdateCatchLeader();               // 0x80269CBC, name descriptive: ACTION_MODE_CATCH_LEADER
    void UpdateRush();                      // 0x8026A010, name descriptive: ACTION_MODE_RUSH
    void UpdateEnchantSword();              // 0x8026A34C, name descriptive: ACTION_MODE_ENCHANT_SWORD
    void UpdateWarp();                      // 0x8026A4FC, name descriptive: ACTION_MODE_WARP
    void UpdateAfterWarp();  // 0x8026A5BC, name descriptive: ACTION_MODE_AFTER_WARP: starts the action after the warp
    void UpdateCounter();                   // 0x8026A628, name descriptive: ACTION_MODE_COUNTER
    void UpdateDefeated();                  // 0x8026A774, name descriptive: ACTION_MODE_DEFEATED
    void UpdateDeath();                     // 0x8026A7AC, name descriptive: ACTION_MODE_DEATH
    void UpdateDropSword();                 // 0x8026A828, name descriptive: ACTION_MODE_DROP_SWORD
    void UpdatePickUpSword();               // 0x8026A8E4, name descriptive: ACTION_MODE_PICK_UP_SWORD
    void UpdateThrowSword();                // 0x8026A9A0, name descriptive: ACTION_MODE_THROW_SWORD
    void UpdateWarpAttack();                // 0x8026AC8C, name descriptive: ACTION_MODE_WARP_ATTACK
    void ResetAction();                     // 0x8026AF24, name descriptive: resets the counters of an action
    void StartDefaultAction();  // 0x8026AF78, name descriptive: starts ACTION_MODE_DEFAULT, the default action
    void StartNormalAttack();               // 0x8026B008, name descriptive: starts ACTION_MODE_NORMAL_ATTACK
    void StartShot();                       // 0x8026B118, name descriptive: starts ACTION_MODE_SHOT
    void StartCombo();                      // 0x8026B430, name descriptive: starts ACTION_MODE_COMBO
    void StartShieldAttack();               // 0x8026B748, name descriptive: starts ACTION_MODE_SHIELD_ATTACK
    void StartHomingShots();                // 0x8026B9F0, name descriptive: starts ACTION_MODE_HOMING_SHOTS
    void StartCatch();                      // 0x8026BB08, name descriptive: starts ACTION_MODE_CATCH
    void StartCatchLeader();                // 0x8026BE2C, name descriptive: starts ACTION_MODE_CATCH_LEADER
    void StartRush();                       // 0x8026C150, name descriptive: starts ACTION_MODE_RUSH
    void StartEnchantSword();               // 0x8026C2C0, name descriptive: starts ACTION_MODE_ENCHANT_SWORD
    void StartWarpAction(int place, int nextAction);  // 0x8026C3E0, name descriptive: starts ACTION_MODE_WARP
    void StartCounter(CharaTask* attacker);  // 0x8026C4E8, name descriptive: starts ACTION_MODE_COUNTER
    void StartDefeated();                   // 0x8026C7A4, name descriptive: starts ACTION_MODE_DEFEATED
    void StartDeath(atn::Vector3 direction);  // 0x8026C844, name descriptive: starts ACTION_MODE_DEATH
    void StartDropSword();                  // 0x8026CB50, name descriptive: starts ACTION_MODE_DROP_SWORD
    void StartPickUpSword();                // 0x8026CC28, name descriptive: starts ACTION_MODE_PICK_UP_SWORD
    void StartThrowSword();                 // 0x8026CDB4, name descriptive: starts ACTION_MODE_THROW_SWORD
    void StartWarpAttack();                 // 0x8026D058, name descriptive: starts ACTION_MODE_WARP_ATTACK
    void ReleaseSword(int state);           // 0x8026D0F8, name descriptive: the sword leaves the hand
    void UpdateSword();                     // 0x8026DB8C, name descriptive: moves the sword
    // 0x8026F38C, name descriptive: place where a warp ends
    void GetWarpPosition(int place, atn::Vector3& position, float& rotationY);
    // 0x8026F9BC, name descriptive: explosion in front of him; the argument is not used
    void StartExplosion(const char* nodeName);

    void ExchangeSword(PlayerTask* player);  // inlined in Em201ZanGurgFinal::UpdateSword, the name is descriptive
    // Inlined everywhere, the name is descriptive. UpdateGuard is short enough to be inlined in Execute with it.
    void StartMotion(int motionNo, int loop, float speed = 1.0f, float blend = 0.0f) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, speed);
        mModel.SetMotion(0, motionNo, blend, loop, 0, 0.1f, 1);
    }

    atn::LH_Binary mParamFile;      // +0x14B0, constructed at 0x80264DEC
    CharaTask* mTarget;             // +0x14B8, 0x80264E14
    int mActionTimer;               // +0x14BC, 0x80264E18
    int mSequence;                  // +0x14C0, "Sequence" of the parameter file: 0 or 1, the part of the battle
    int mActionState;               // +0x14C4, 0x80264E20
    float mUnk14C8;                 // +0x14C8, 0x80264E24, never read
    int mAttackCount;               // +0x14CC, 0x80264E28: attacks since the last special one
    int mUnk14D0;                   // +0x14D0, 0x80264E2C, only set by the constructor
    int mComboOK[6];                // +0x14D4, "ComboOK" of the parameter file (0x80265A54)
    int mExplosionTime;             // +0x14EC, frames that the sword still makes explosions; set by
                                    // ACTION_MODE_ENCHANT_SWORD
    int mExplosionEfpTime;          // +0x14F0, 0x80264E34: frames until the effect of an explosion is cleared
    atn::Vector3 mCenterPoint;      // +0x14F4, "CenterPoint" of the parameter file (0x80265894)
    int mAtkInterval;               // +0x1500, "AtkInterval" of the parameter file (0x80264E44)
    int mGuardHitCount;             // +0x1504, 0x80264E48: hits on the shield since the last counter
    int mCatchHit;                  // +0x1508, 0x80264E4C: somebody was caught
    CharaTask* mCaughtChara;        // +0x150C, 0x802697E0
    atn::Vector3 mShotDirection;    // +0x1510, 0x802687DC
    atn::Vector3 mWarpPosition;     // +0x151C, 0x8026A560
    float mWarpRotationY;           // +0x1528, 0x8026A570
    int mAfterWarpAction;           // +0x152C, 0x80264E5C
    atn::Vector3 mMoveDirection;    // +0x1530, 0x8026C218
    float mUnk153C;                 // +0x153C, 0x80264E6C, only cleared
    float mMoveDistance;            // +0x1540, 0x80264E70
    int mIsDefeated;                // +0x1544, 0x80264E74: defeated in the first sequence,
                                    // the ACTION_MODE_DEFEATED follows
    unsigned char mUnk1548[0x10];   // +0x1548, never used
    atn::Vector3 mDamageRotation;   // +0x1558, 0x8026CB1C, against the push of the last hit; never read
    atn::EfpFile mBs007aEfp;        // +0x1564, constructed at 0x80264E84
    atn::EfpFile mBs065aEfp;        // +0x1570, constructed at 0x80264E8C
    atn::EfpFile mBs065cEfp;        // +0x157C, constructed at 0x80264E94
    atn::EfpFile mBu031aEfp;        // +0x1588, constructed at 0x80264E9C
    atn::EfpFile mBs064aEfp;        // +0x1594, constructed at 0x80264EA4
    atn::EfpFile mBu032aEfp;        // +0x15A0, constructed at 0x80264EAC
    atn::EfpFile mBu033aEfp;        // +0x15AC, constructed at 0x80264EB4
    atn::EfpFile mBs063aEfp;        // +0x15B8, constructed at 0x80264EBC
    atn::EfpFile mBu040aEfp;        // +0x15C4, constructed at 0x80264EC4
    atn::EfpFile mBu040dEfp;        // +0x15D0, constructed at 0x80264ECC
    atn::EfpFile mBu040eEfp;        // +0x15DC, constructed at 0x80264ED4
    atn::EfpFile mBu040fEfp;        // +0x15E8, constructed at 0x80264EDC
    atn::EfpFile mBu040hEfp;        // +0x15F4, constructed at 0x80264EE4
    atn::EffFile mBu040g01Eff;      // +0x1600, constructed at 0x80264EEC
    atn::EfpFile mWe006Efp;         // +0x160C, constructed at 0x80264EF4
    atn::EfpFile mBs073fEfp;        // +0x1618, constructed at 0x80264EFC
    Arms* mSword;                   // +0x1624, sword that was thrown; after an exchange that of the leader (0x80265294)
    Arms* mOwnSword;                // +0x1628, his own sword (0x80265298)
    int mOwnSwordTaken;             // +0x162C, 0x80264F04: its own sword was in the hands of the player
    int mSwordOut;                  // +0x1630, is the sword out of his hand (0x80264F10)
    int mShieldBroken;              // +0x1634, is the shield broken (0x80264F18)
    int mUnk1638;                   // +0x1638, 0x80264F1C, only set by the constructor
    int mIsFinalDefeated;           // +0x163C, 0x80264F20: defeated in the second sequence
    int mSwordAttention;            // +0x1640, 0x80264F24: the camera follows the sword
    int mWatchSword;                // +0x1644, 0x80264F28: thrown by ACTION_MODE_DROP_SWORD; the camera may follow it
    int mThrowAtSeiren;             // +0x1648, 0x80264F2C: every second throw
                                    // of the sword is for Seiren
    int mGuardTime;                 // +0x164C, 0x80264F30
    int mBu040aEfpPlayed;           // +0x1650, 0x80264F34
    int mBu040aEfpWait;             // +0x1654, 0x80264F38
    int mShieldHP;                  // +0x1658, strength of the shield (0x80265780)
    int mMaxShieldHP;               // +0x165C, "ShieldHP" of the parameter file (0x80265778)
    int mSwordState;                // +0x1660, SWORD_STATE_
    float mSwordAngle;              // +0x1664, angle of the falling sword (0x8026D8FC)
    float mSwordRate;               // +0x1668, how far the sword has come, 0 to 1 (0x8026D2CC)
    atn::Vector3 mSwordStart;       // +0x166C, where the sword starts (0x8026D2FC)
    atn::Vector3 mSwordEnd;         // +0x1678, where the sword ends (0x8026D3A8)
    int mSwordHitId;                // +0x1684, hit id of the sword (0x8026D438)
    int mDamagedCount;              // +0x1688, 0x80264F3C: hits since the last ACTION_MODE_HOMING_SHOTS
    atn::MindowsScopePtr mMindows;  // +0x168C, destroyed at 0x8026536C
    int mDebugDisp;                 // +0x1690, debug label "DebugDisp"
    // +0x1694: tail padding or an unused member
};

#endif  // EM201ZANGURGFINAL_H
