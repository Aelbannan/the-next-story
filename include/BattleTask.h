#pragma once
#ifndef BATTLETASK_H
#define BATTLETASK_H

#include "AttackInfo.h"
#include "Bullet.h"
#include "HomingBullet.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Task.h"
#include "atn/Texture.h"
#include "atn/MindowsScopePtr.h"
#include "atn/ModelBase.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/static_deque.h"
#include "atn/static_vector.h"
#include "std/pair.h"

#include <macros.h>
#include <string.h>
#include "boost/array.h"

class BattleCharaTask;
class CharaTask;
class HomingParam;

namespace atn {
class ColliBase;
class D2A_Task;
}  // namespace atn

namespace db {
struct Skill;

namespace wp {
struct SP;
}
}  // namespace db

// One entry for each character that BattleTask::Attack hits, sizeof 8.
// Member names without a source in their comment are descriptive.
class AttackResult {
public:
    CharaTask* mChara;    // +0x00, 0x800F8C6C stores the attacker
    unsigned int mFlags;  // +0x04, AttackInfo::mResultFlags
};

// sizeof 0x3E3B0 (0x800F13BC), vtable 0x80779DA0, constructor 0x800F1430. The layout follows the constructor and the
// destructor; ranges that neither they nor the users touch have the name mUnk. LastWorld_tools.rso names the nested
// types BetoModel, HateStruct, HateLine, HateLineEff, BattlePower, AttackLog and SITUATION_TYPE, but not their members.
// Member names without a source in their comment are descriptive.
class BattleTask : public atn::Task {
public:
    // Values of mAimEffState. Names descriptive.
    enum { AIM_EFF_NONE = 0, AIM_EFF_SHOWN = 1, AIM_EFF_ENDS = 2 };
    enum { CHARA_MAX = 72, BULLET_MAX = 256, HOMING_BULLET_MAX = 32 };

    // Kinds of AddLogEvent, the rows of LOG_LINES in BattleTask.cpp in their order. The names are those of the texts of
    // the rows; NONE, FRIEND_GROWTH_SKILL (a second row with ID_LOG_FRIEND_SKILL) and TEXT are descriptive.
    enum {
        LOG_EVENT_NONE = 0,
        LOG_EVENT_GET_ITEM = 1,
        LOG_EVENT_GET_APPRAISE_ITEM = 2,
        LOG_EVENT_GET_MONEY = 3,
        LOG_EVENT_LOST_MONEY = 4,
        LOG_EVENT_SURROUNDED = 5,
        LOG_EVENT_ENEMY_DEAD = 6,
        LOG_EVENT_FRIEND_DEAD = 7,
        LOG_EVENT_ENEMY_BAD_CONDITION = 8,
        LOG_EVENT_FRIEND_BAD_CONDITION = 9,
        LOG_EVENT_ENEMY_BAD_CONDITION_REGIST = 10,
        LOG_EVENT_FRIEND_BAD_CONDITION_REGIST = 11,
        LOG_EVENT_ENEMY_SKILL = 12,
        LOG_EVENT_FRIEND_SKILL = 13,
        LOG_EVENT_FRIEND_GROWTH_SKILL = 14,          // value: number of a db::SkillGrowth
        LOG_EVENT_CHECK_POINT = 15,
        LOG_EVENT_GROWTH_LEVEL = 16,
        LOG_EVENT_GROWTH_HP = 17,
        LOG_EVENT_GROWTH_ATK = 18,
        LOG_EVENT_GROWTH_DEF = 19,
        LOG_EVENT_LEARN_SKILL = 20,
        LOG_EVENT_TEXT = 21,                         // value: number of the text
        LOG_EVENT_REVIVE = 22,
        LOG_EVENT_DOPING_HP = 23,
        LOG_EVENT_DOPING_ATK = 24,
        LOG_EVENT_DOPING_DEF = 25,
        LOG_EVENT_DOPING_MATK = 26,
        LOG_EVENT_DOPING_MDEF = 27,
        LOG_EVENT_DOPING_AGI = 28,
        LOG_EVENT_DOPING_SKILL_HASTE = 29,
        LOG_EVENT_DOPING_SKILL_GATHERING = 30,
        LOG_EVENT_DOPING_ARROW_DAMAGE = 31
    };

    // Which side is winning (0x8010AEF4). The names of the values are descriptive.
    enum SITUATION_TYPE {
        SITUATION_UNK0 = 0,
        SITUATION_ADVANTAGE = 1,
        SITUATION_NONE = 2,  // no battle
        SITUATION_DISADVANTAGE = 3
    };

    // sizeof 0x21C, inline destructor 0x800F1F38. The model is ef_neb01o.model.
    struct BetoModel {
        BetoModel();  // 0x8010D808

        // Scales the nodes of the model around the same nodes of the character. The name is descriptive.
        void ScaleNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                       const atn::ModelNodeCallbackContext& context);  // 0x8010D854, name descriptive, weak

        int mUsed;              // +0x000, is the model in use
        atn::ModelBase mModel;  // +0x004
        CharaTask* mChara;        // +0x218, character that uses the model (BattleTask::AddBetoModel)
    };

    // What one enemy thinks of every character, sizeof 0x934. The name is in LastWorld_tools.rso, whose debug symbols
    // have the types of the members of this class in the same order.
    struct HateStruct {
        HateStruct();   // 0x80108090
        ~HateStruct();  // 0x80108150
        void Reset();   // 0x801081D8, descriptive name
        // Inlined in the constructor and in BattleTask::ClearBattle; the name is descriptive.
        void Clear() {
            mChara = 0;
            mUnk92D = false;
            mHatedRate = 1.0f;
            mIsStolen = false;
            mNeedReset = false;
            Reset();
        }
        // 0x80108378, name descriptive: number of the character in the BattleTask, -1 if there is none
        int GetCharaIndex(const CharaTask* chara);
        void AddDamageHate(int index, int hate);  // 0x801088B8, name descriptive
        // 0x8010895C, name descriptive: removes the entry of the character, or all of them
        void RemoveDamageHate(int index, int all);
        // 0x801083D8, name descriptive: hate of that character with the modifiers applied
        int CalcHate(int index) const;

        BattleCharaTask* mChara;       // +0x000
        CharaTask* mNearest;           // +0x004, the nearest character of the other side (BattleTask::Execute)
        int mHate[CHARA_MAX];          // +0x008, by index in mHate of BattleTask (0x801028E4)
        float mHateRate[CHARA_MAX];    // +0x128, 1
        float mHatedRate;              // +0x248, 1
        float mDistance[CHARA_MAX];    // +0x24C
        int mAttractHate[CHARA_MAX];   // +0x36C
        int mSkillHate[CHARA_MAX];     // +0x48C
        int mSkillHateTime[CHARA_MAX];  // +0x5AC
        int mHateRand;                 // +0x6CC, random, 0 to 70
        short* mDamageHate;            // +0x6D0, mDamageHateNum elements, 0
        short* mDamageHateIndex;       // +0x6D4, mDamageHateNum elements, -1
        int mDamageHateNum;            // +0x6D8, 5 in the story, 10 in multiplayer
        int mTimer;                    // +0x6DC
        int mIgnoreLongTime;           // +0x6E0
        float mIgnoreLongRate[CHARA_MAX];  // +0x6E4
        int mKyoroTime;                // +0x804
        int mNoTargetTime;             // +0x808
        int mBonusHate[CHARA_MAX];     // +0x80C
        unsigned char mKyoroDone;      // +0x92C, set once the look around was tried,
                                       // cleared while the player does not hide
        bool mUnk92D;                  // +0x92D, only cleared
        bool mIsStolen;                // +0x92E
        bool mNeedReset;               // +0x92F
        unsigned int mAttractHateTime;  // +0x930
    };

    // sizeof 0x78.
    struct HateLine {
        // Bits of mFlags. Names descriptive.
        enum {
            FLAG_SHOWN = 1,      // in this frame
            FLAG_WAS_SHOWN = 2,  // in the frame before
            FLAG_ATTACK = 0x10   // the line of an attack
        };
        HateLine() : mGrowTime(0), mType(0), mFlags(0) {}

        // Inlined in BattleTask::UpdateHateLines; the name is descriptive.
        void Clear() {
            if ((mFlags & FLAG_SHOWN) == FLAG_SHOWN) {
                mFlags |= FLAG_WAS_SHOWN;
            } else {
                mFlags &= ~FLAG_WAS_SHOWN;
            }
            mFlags &= ~FLAG_SHOWN;
        }
        // Inlined in BattleTask::UpdateHate; the name is descriptive.
        void Reset() {
            bool shown = (mFlags & FLAG_SHOWN) != 0;
            mGrowTime = 0;
            mFlags = 0;
            mType = 0;
            if (shown) {
                mFlags |= FLAG_SHOWN;
            }
        }

        atn::Matrix3x4 mLineMatrix;  // +0x00, matrix of the effect mLineEff of HateLineEff
        atn::Matrix3x4 mTipMatrix;  // +0x30, matrix of the effect mTipEff of HateLineEff
        atn::Vector3 mLastEnd;   // +0x60, last end of the line
        float mLastLength;       // +0x6C, last length of the line
        int mGrowTime;           // +0x70, frames until the line is complete, starts at 12
        unsigned short mType;    // +0x74, kind of the line (BattleTask::DrawHateLine), 1 and 3 use mAttractHateLineEff
        unsigned short mFlags;   // +0x76
    };

    // sizeof 0x18.
    struct HateLineEff {
        // Inlined in BattleTask::LoadCommonResource and IsLoadingCommonResource; the names are descriptive.
        void LoadRequest(const char* lineName, const char* tipName) {
            mLineEff.LoadRequest(lineName);
            mTipEff.LoadRequest(tipName);
        }
        bool IsLoading() {
            bool result = false;
            if (mLineEff.IsLoading() || mTipEff.IsLoading()) {
                result = true;
            }
            return result;
        }

        atn::EffFile mLineEff;  // +0x00, ef_*a
        atn::EffFile mTipEff;  // +0x0C, ef_*b
    };

    // Remaining strength of both sides (0x8010ACCC), sizeof 0x14. The names of the members are descriptive.
    struct BattlePower {
        BattlePower() { Clear(); }

        void Clear() {
            mPlayerPower = 0;
            mEnemyPower = 0;
            mPlayerNum = 0;
            mEnemyNum = 0;
            mHasBoss = false;
        }
        bool IsBattle() const { return mPlayerPower > 0 && mEnemyPower > 0; }

        int mPlayerPower;  // +0x00, levels of the players, each times the part of its lives that is left
        int mEnemyPower;   // +0x04, levels of the enemies
        int mPlayerNum;  // +0x08
        int mEnemyNum;   // +0x0C
        bool mHasBoss;   // +0x10, a boss is among the enemies
    };

    // sizeof 0x28.
    struct AttackLog {
        AttackLog()
            : mType(2), mSkill(0), mPosition(0.0f, 0.0f, 0.0f), mRotation(0.0f, 0.0f, 0.0f), mRadius(0.0f), mFrame(0) {}

        int mType;                // +0x00, the enum TYPE of the RSO; 1 an explosion
        const db::Skill* mSkill;  // +0x04
        atn::Vector3 mPosition;   // +0x08
        atn::Vector3 mRotation;   // +0x14
        float mRadius;            // +0x20, reach of the skill (BattleTask::Explode)
        int mFrame;               // +0x24
    };

    // How much a character should help each of the others of its side (0x8010C3E4), sizeof 0x120. The name is in
    // LastWorld_tools.rso, assigned by its use.
    struct HelpData {
        HelpData() { memset(this, 0, sizeof(*this)); }

        int mValues[CHARA_MAX];
    };

    // Sphere of a character that is aimed at, filled by BattleTask::FindLockOnPoint and FindSlashLockOnPoint, sizeof
    // 0x18. Descriptive names.
    struct LockOnPoint {
        LockOnPoint() : mChara(0), mUnk04(0), mIndex(0), mPosition(0.0f, 0.0f, 0.0f) {}

        CharaTask* mChara;       // +0x00
        int mUnk04;              // +0x04, not set there, only set by the constructor
        int mIndex;              // +0x08, in mDamageSpheres
        atn::Vector3 mPosition;  // +0x0C
    };

    // Character with the sign of an encirclement over its head (0x8010A4A8), sizeof 0xC. The name is in
    // LastWorld_tools.rso: the element of its only static_vector<, 4>.
    struct SurroundInfo {
        // Is it on the other side, or charmed or a shade on the own side?
        // Inlined in BattleTask::SetSurroundEffect and UpdateSurroundEffects; descriptive name.
        bool IsEnemy() const;

        CharaTask* mChara;  // +0x00
        int mTimer;         // +0x04, frames until the sign ends
        int mLoopStarted;   // +0x08, is the second effect started
    };

    BattleTask(atn::Task* parent);  // 0x800F1430
    virtual ~BattleTask();          // 0x800F1F94
    bool Query();  // 0x800F26D4
    virtual void Execute();         // 0x800F3EF4
    virtual void Draw();            // 0x800F5314

    static BattleTask* SetTask(atn::Task* parent);  // 0x800F13BC, creates and returns instance_

    // Inlined in GameUI::UpdateEnemyNames, descriptive.
    int GetReticleOnEnemy() const { return mReticleOnEnemy; }
    atn::Task* GetReticleChara() const { return mReticleChara; }
    atn::ColliBase* GetReticleColli() { return mReticleColli; }
    // 0x8013A194, name in LastWorld_tools.rso, assigned by elimination
    static BattleTask* Order() { return instance_; }

    // 0x8013A19C, name descriptive: weak function in the game
    void SetDisableSP(int disableSP) { mDisableSP = disableSP; }
    int GetHitId();  // 0x800F8548
    // Fires SkillBase::Effect::mBulletNum bullets, homing ones if homing is set. Returns 0 only without a skill.
    // 0x800F8574
    int Throw(CharaTask* owner, const db::Skill* skill, const atn::Vector3& position, const atn::Vector3& direction,
              const HomingParam* homing, unsigned int flags, int delay, float distance, float explodeScale);
    // 0x800F8C6C
    int Attack(AttackResult* results, int resultMax, CharaTask* attacker, const db::Skill* skill, int hitId,
               float angle, int time, int hitMax);
    // 0x802F0964
    int Attack(CharaTask* attacker, const db::Skill* skill, int hitId, float angle, int time, int hitMax) {
        return Attack(0, 0, attacker, skill, hitId, angle, time, hitMax);
    }

    // Hits the target with db::SKILL_ID_DEBUG_KILL (0x800FDE60). The name is from LastWorld_tools.rso, whose
    // parameters (two characters and a vector by value) no other function of the class has.
    int ExecDeadDamage(CharaTask* attacker, CharaTask* target, const atn::Vector3 direction);
    int ApplyHit(AttackInfo& info);  // 0x800FDF14, name descriptive: carries out one hit
    void UpdateTarget(BattleCharaTask* chara);  // 0x80103600, name descriptive
    static float GetWeakenedHate(float hate);
    void UpdateHate();  // 0x80103FD4, name descriptive
    // 0x80100BB8, name descriptive: asked when FindLockOnPoint finds nothing, with the same arguments; always 0
    int FindOtherLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation, float length,
                             float theta);
    Bullet* GetFreeBullet();                       // 0x801010A0, name descriptive: first unused bullet or null
    HomingBullet* GetFreeHomingBullet();           // 0x801010E8, name descriptive: first unused homing bullet or null
    void MoveBullets();                            // 0x80101138, name descriptive: moves the bullets that are in use
    void ClearBullets();                           // 0x801011B8, name descriptive: ends all bullets
    void FreeBullets();                            // 0x8010129C, name descriptive: slot 4 of every bullet
    // Effect of a hit; type counts from 1.
    // 0x80101434, name descriptive
    void PlayHitEfp(const atn::Vector3& position, const atn::Vector3& rotation, int type, int size);
    // Effects and sounds for the condition flags that have started or ended.
    void PlayConditionEffect(const atn::Vector3& position, const atn::Vector3& rotation, unsigned int condition,
                             unsigned int oldCondition, const CharaTask* chara);  // 0x80101524, name descriptive
    // 0x801021B4, name descriptive: what the camera aims at
    void SetAimTarget(atn::ColliBase* colli, int enemy, int gimmick);
    // Not in the game: what the reticle of one player is, for CoopPlayers.
    struct Reticle {
        int mShown = 0;
        atn::Vector2 mStick = atn::Vector2(0.0f, 0.0f);
        atn::Vector2 mPrevStick = atn::Vector2(0.0f, 0.0f);
        atn::Vector2 mCenter = atn::Vector2(0.0f, 0.0f);
        atn::Vector2 mCenterGoal = atn::Vector2(0.0f, 0.0f);
        int mArrowShown = 0;
        float mArrowAlpha = 0.0f;
        atn::Vector3 mArrowDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
        atn::Vector3 mArrowGoalDirection = atn::Vector3(0.0f, 0.0f, 1.0f);
        atn::Task* mChara = 0;
        atn::Task* mGimmick = 0;
        atn::ColliBase* mColli = 0;
        int mOnGimmick = 0;
        int mOnEnemy = 0;
        float mTimer = 0.0f;
    };
    void SwapReticle(Reticle& other);
    void UpdateReticle();
    void DrawReticleLayouts();  // of the second player, while theirs is the one here
    void AddChara(BattleCharaTask* chara);  // 0x801027A4, name descriptive: adds the character to mHate
    // 0x80102824, name descriptive: replaces a character
    void ReplaceChara(const CharaTask* chara, BattleCharaTask* newChara);
    int GetCharaIndex(const CharaTask* chara);     // 0x80102890, descriptive name; -1 if there is none
    // Hate of one character towards another, or of all of them towards it if chara is null.
    void SetHate(const CharaTask* chara, const CharaTask* target, int hate);  // 0x801028E4, name descriptive
    void ClearIgnoreLongRate(const CharaTask* chara, const CharaTask* target);  // 0x8010337C, name descriptive
    // 0x80103484, name descriptive: HateStruct::CalcHate, or the mean of all
    int GetHateValue(const CharaTask* chara, const CharaTask* target);
    HateStruct* GetHateStruct(const CharaTask* chara);  // 0x80103F60, descriptive name; null if there is none
    void SetHateAttRange(int range);               // 0x80105510, name inferred from LastWorld_tools.rso
    void PlayAimEff(const atn::Vector3* position, int restart, float scale);  // 0x8010743C, name descriptive
    void PlayWarpEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x8010653C, name descriptive
    void StopAimEff();  // 0x80107574, name descriptive
    // Pops up the amount of a damage or a recovery at a position. flags go to the PopupTask; with skipZero an empty
    // damage shows nothing.
    void PopupDamage(Battle::ApplyResult& result, const atn::Vector3& position, CharaTask* attacker,
                     CharaTask* target, unsigned int flags, int skipZero);  // 0x80108C10, name descriptive
    // Adds the line of an event of the battle to the LogMessageTask. The kind, a LOG_EVENT_, selects the text and
    // its arguments: a number of an item, a weapon, a skill or a text, or plain numbers.
    void AddLogEvent(int kind, const CharaTask* chara, int value, int num);  // 0x801092C8, name descriptive
    void AddLogMessage(const wchar_t* text);  // 0x80109828, name descriptive: adds a line to the LogMessageTask
    // 0x80109864, name descriptive: line about a special effect of a weapon
    void AddWeaponSPLog(const db::wp::SP* sp, const CharaTask* chara);
    // 0x80108F38, name descriptive: pops up the text of a condition flag
    void PopupCondition(const atn::Vector3& position, unsigned int condition);
    // 0x8010C948, name descriptive: the character with the highest value in its row of mHelpData
    CharaTask* GetHelpTarget(const CharaTask* chara);
    float GetMagicTension(const CharaTask* chara);  // 0x8010CCD8, name descriptive
    void AddReplayMorale();  // 0x8010AB34, name descriptive
    void AddAttractHateMorale();  // 0x8010AB94, name descriptive
    void StartBattlePower();  // 0x8010ABF4, name descriptive: starts the measurement of the battle power
    void EndBattlePower();  // 0x8010AC60, name descriptive
    void UpdateBattlePower();  // 0x8010ACCC, name descriptive
    void UpdateSituation();  // 0x8010AEF4, name descriptive: updates the situation
    float GetSpeedUpChargeRate();  // 0x8010CA24, name descriptive
    float GetSpeedUpAttackBonus();  // 0x8010CA2C, name descriptive
    float GetSpeedUpMotionRate();  // 0x8010CA34, name descriptive
    float GetPlayerMPRecoveryRate(const CharaTask* chara);  // 0x8010CCD0, name descriptive
    bool IsThrustSkill(const db::Skill* skill);  // 0x8010D770, name descriptive: one of the SKILL_ID_THRUST_
    bool IsBurstArrow(const db::Skill* skill);  // 0x8010D7B4, name descriptive: an arrow that bursts

    // Remove the effects of one group whose key (see atn::eff::nbEffGroup) is the character or its model.
    void StopChargeEfp(const CharaTask* chara);  // 0x801059F8, name descriptive
    void StopChantEfp(const CharaTask* chara);  // 0x80105B3C, name descriptive
    void StopAttractHateStartEfp(const CharaTask* chara);  // 0x80105F3C, name descriptive
    void StopAttractHateEfp(const CharaTask* chara);  // 0x8010607C, name descriptive
    void StopExplosionLevelEfp(const CharaTask* chara);  // 0x8010652C, name descriptive
    void StopBetrayEfp(const atn::ModelBase* model);  // 0x80107850, name descriptive
    void StopPoisonEfp(const atn::ModelBase* model);  // 0x801079B0, name descriptive
    void StopBetrayEfp2(const atn::ModelBase* model);  // 0x80107B20, name descriptive
    void StopBetoEfp(const atn::ModelBase* model);  // 0x80107BD8, name descriptive
    void StopCurseEffect(const CharaTask* chara, unsigned int stop);  // 0x80107CA8, name descriptive
    void StopSilenceEfp(const atn::ModelBase* model);  // 0x80107D94, name descriptive
    void StopGuardBreakEfp(const atn::ModelBase* model);   // 0x80107E58, name descriptive
    void StopWeakPoisonEfp(const atn::ModelBase* model);  // 0x80107F10, name descriptive
    void StopSlipEfp(const atn::ModelBase* model);  // 0x80107FC8, name descriptive

    // Start one effect on the model; the key and the number of the group are for the GroupClear function that ends it.
    void PlayChargeEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x80105950, name descriptive
    void PlayChargeFullEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x80105A08, name descriptive
    // 0x80105AB0, name descriptive
    void PlayChantEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color);
    // 0x80105B4C, name descriptive
    void PlayChantLoopEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color);
    void PlayVanishEfp(const atn::ModelBase* model);  // 0x80105BD8, name descriptive
    void PlayAttractHateChargeEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x80105C9C, name descriptive
    void PlayAttractHateEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x80105F4C, name descriptive
    void PlayAttractHateEndEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x8010608C, name descriptive
    // 0x80105DCC, name descriptive
    void PlayAttractHateStartEfp(const CharaTask* chara, const atn::ModelBase* model, int no);
    // 0x801061BC, name descriptive
    void PlayExplosionLevelEfp(const CharaTask* chara, const atn::ModelBase* model, int level);
    void StopWarpEfp(const CharaTask* chara);  // 0x801065E4, name descriptive
    // 0x801065F4, name descriptive
    void PlayHateEfp(const CharaTask* chara, const atn::ModelBase* model, const atn::Color& color);
    void PlayTensionMaxEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x80106680, name descriptive
    void PlayArmsUsedUpEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80106728, name descriptive
    void PlayDefenseDownStartEfp(const CharaTask* chara, const atn::ModelBase* model);  // 0x801067D0, name descriptive
    // 0x801070C8, name descriptive
    void PlayApplyEfp(int id, const CharaTask* key, int group, const atn::ModelBase* model,
                      const atn::Vector3& position, const atn::Vector3& rotation, float scale, const atn::Color& color);
    // 0x80107168, name descriptive
    void PlayExplodeEfp(int id, const CharaTask* key, int group, const atn::ModelBase* model,
                        const atn::Vector3& position, const atn::Vector3& rotation, float scale,
                        const atn::Color& color);
    void PlayExplodeSe(int id, const atn::Vector3& position, float volume);  // 0x80107208, name descriptive
    bool AddBetoModel(CharaTask* chara);  // 0x80107274, name descriptive
    void RemoveBetoModel(const CharaTask* chara);  // 0x80107380, name descriptive
    void PlayParalyzedEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x801076D0, name descriptive
    void StopParalyzedEfp(const atn::ModelBase* key, unsigned int stop);  // 0x80107798, name descriptive
    void PlayBetrayEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x801077A8, name descriptive
    void PlayStoneEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107860, name descriptive
    void PlayPoisonEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107908, name descriptive
    void PlayPiyoEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x801079C0, name descriptive
    void StopPiyoEfp(const atn::ModelBase* key);  // 0x80107A68, name descriptive
    void PlayBetrayEfp2(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107A78, name descriptive
    void PlayBetoEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107B30, name descriptive
    void PlayCurseEffect(const CharaTask* chara, const atn::ModelBase* model);  // 0x80107BE8, name descriptive
    // 0x80107CEC, name descriptive
    void PlaySilenceEfp(const atn::ModelBase* key, const atn::ModelBase* model, float scale);
    // 0x80107DA4, name descriptive
    void PlayGuardBreakEfp(const atn::ModelBase* key, const atn::ModelBase* model, const atn::Vector3& position,
                           float scale);
    void PlayWeakPoisonEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107E68, name descriptive
    // 0x80107F20, name descriptive
    void PlaySlipEfp(const atn::ModelBase* key, const atn::ModelBase* model, float scale);
    void PlaySleepEfp(const atn::ModelBase* key, const atn::ModelBase* model);  // 0x80107FD8, name descriptive
    void StopSleepEfp(const atn::ModelBase* key);  // 0x80108080, name descriptive
    void UpdateAttackerNum(CharaTask* target);  // 0x80103E60, name descriptive
    void UpdatePlayerTargets();  // 0x801058F8, name descriptive
    void LoadBattleResource();  // 0x800F2C9C, name descriptive
    void ReleaseBattleResource();  // 0x800F3170, name descriptive
    bool IsLoadingBattleResource();  // 0x800F3490, name descriptive
    void LoadCommonResource();  // 0x800F39A4, name descriptive
    bool IsLoadingCommonResource();  // 0x800F3B4C, name descriptive
    void ClearCharaData();  // inlined, the name is descriptive
    // Adds a character that can be aimed at. Inlined three times in BattleTask::Execute, the name is descriptive.
    void AddTarget(CharaTask* chara) {
        if (!mTargets.full()) {
            mTargets.push_back(chara);
        }
    }
    void ClearBattle();  // 0x800F3D28, name descriptive
    // 0x800F72F4, name descriptive: draws the hate line of a character
    void DrawHateLine(BattleCharaTask* chara, int useMagicColor);
    // 0x800FB1BC, name descriptive
    void PlayExplosion(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                       const atn::Vector3& rotation, unsigned int flags, int useOwnSkill, float scale);
    // 0x800FB4B0, name descriptive
    bool ApplySkillInRange(CharaTask* attacker, const db::Skill* skill, int hitId, const atn::Vector3& position,
                           int popupOnScreen, int time, int unused, int effect);
    // 0x800FBA30, name descriptive
    int ExplodeWithSPAttacker(CharaTask* attacker, CharaTask* owner, const db::Skill* skill, int hitId,
                              const atn::Vector3& position, const atn::Vector3& rotation);
    // 0x800FBA9C, name descriptive
    int FindAttackHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId, float angle);
    // 0x800FBE70, name descriptive
    int FindExplodeHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                             const atn::Vector3& position, int ignoreTargetType, int type);
    // 0x800FC1D0, name descriptive
    int FindBulletHitSphere(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId,
                            const atn::Vector3& position, int ignoreTargetType, int type);
    // 0x800FC410, name descriptive
    int ApplyAttackHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId, int time);
    // 0x800FCD24, name descriptive
    void ApplyExplodeHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId,
                         const atn::Vector3& position, int time, float radius, float attackPowerRate,
                         AttackInfo* result);
    // 0x800FD658, name descriptive
    int ApplySkillHit(CharaTask* attacker, CharaTask* target, const db::Skill* skill, int hitId, int popupOnScreen,
                      int time);
    int Explode(CharaTask* attacker, const db::Skill* skill, int hitId, const atn::Vector3& position,
                const atn::Vector3& rotation, float radius, int ignoreTargetType, int time, int unused, int type,
                float attackPowerRate);  // 0x800FAB80
    // 0x800FDB20, name descriptive
    int ApplyBulletHit(CharaTask* attacker, CharaTask* target, int no, const db::Skill* skill, int hitId,
                       const atn::Vector3& position, const atn::Vector3& direction, float unusedForce, int time);
    // 0x800FFE68, name descriptive
    CharaTask* FindTargetInDirection(const CharaTask* chara, const atn::Vector3& rotation, int includeNpc,
                                     int preferAttackers, float length, float theta);
    // 0x801002DC, name descriptive
    CharaTask* FindAimTarget(const CharaTask* chara, const atn::Vector3& position, const atn::Vector3& direction,
                             int includeNpc, float length, float theta);
    // 0x801004FC, name descriptive
    bool FindLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation, float length,
                         float theta);
    // 0x8010089C, name descriptive
    bool FindSlashLockOnPoint(LockOnPoint& point, const CharaTask* chara, const atn::Vector3& rotation, float length,
                              float theta);
    void InitMindows();  // 0x80100BF0, name descriptive
    static void OnChangeDrawHateArrow(void* listener, void* value);  // 0x80100BC0, name descriptive
    int CountHitBullets(const CharaTask* chara);  // 0x80101340, name descriptive
    void PlayAttackHitEff(const AttackInfo& info);  // 0x801018E4, name descriptive
    void PlayAttackHitSe(const AttackInfo& info);  // 0x80101CDC, name descriptive
    void DrawReticle(int unused);  // 0x8010220C, name descriptive
    // 0x80102A40, name descriptive
    void AddAttractHate(const CharaTask* chara, const CharaTask* target, int hate, int minHate);
    // 0x80102EAC, name descriptive
    void AddHate(const CharaTask* chara, const CharaTask* target, int hate, int unused);
    void RemoveDamageHate(const CharaTask* chara, const CharaTask* target, int hate);  // 0x801031D0, name descriptive
    // 0x80103B58, name descriptive
    bool IsEnableTarget(const CharaTask* chara, const CharaTask* target, bool checkRate);
    void UpdateHateLines(int isWide);  // 0x801055A8, name descriptive
    void PlayAttackMotionEfp(CharaTask* chara);  // 0x80106878, name descriptive
    void UpdateAimEff();  // 0x80107584, name descriptive
    void UpdateLookTarget(CharaTask* chara);  // 0x80108A54, name descriptive
    void UpdateLookTarget(CharaTask* chara, const atn::Vector3& rotation);  // 0x80108A5C, name descriptive
    // 0x80109950, name descriptive: where it goes in the fight around its target
    atn::Vector3 CalcBattlePosition(CharaTask* chara);
    void UpdateEnemyNotice();  // 0x80109F7C, name descriptive
    void UpdateBullets();
    void UpdateUnkCBAC();
    void PlaySplash(const atn::Vector3& start, const atn::Vector3& end, float radius);  // 0x8010A308, name descriptive
    // 0x8010A4A8, name descriptive: the character is surrounded in this frame
    void SetSurroundEffect(CharaTask* chara);
    void UpdateSurroundEffects();  // 0x8010A868, name descriptive: updates mSurroundMarks
    float GetSurroundEffectScale(const CharaTask* chara) const;
    bool CanShootArea(const CharaTask* attacker, const CharaTask* target);  // 0x8010B180, name descriptive
    float CalcForce(int power, const AttackInfo* info);  // 0x8010B250, name descriptive
    bool AddHitSPs(AttackInfo& info);    // 0x8010B398, name descriptive
    void CalcWeaponPassiveSp(CharaTask* chara);  // 0x8010C00C, name in LastWorld_tools.rso, likely this one
    void UpdateHelpData();  // 0x8010C3E4, name descriptive
    float CalcMoveSpeed(const CharaTask* chara, float speed);  // 0x8010CA3C, name descriptive
    float CalcChantSpeed(const CharaTask* chara, float speed);  // 0x8010CB2C, name descriptive
    // 0x8010CD3C, name descriptive
    bool CheckAutoSkill(int skillGrowth, const CharaTask* chara, const CharaTask* target);
    void StartAutoSkill(int skillGrowth, CharaTask* chara, CharaTask* target);  // 0x8010CF28, name descriptive
    void ShowArrow(atn::Vector3 position);  // 0x8010D320, name descriptive

    int GetCharaNum() const { return mCharaNum; }
    // Character by index, inlined at every use (0x80108424). The name is descriptive.
    BattleCharaTask* GetChara(int index) {
        if (index < 0 || mCharaNum <= index) {
            return 0;
        }
        return mHate[index].mChara;
    }
    // Inlined in BattleTask::AddReplayMorale and AddAttractHateMorale; name and argument from LastWorld_tools.rso.
    void AddFriendMorale(float value) {
        mMorale = MAX(0.0f, MIN(mMorale + value, mMoraleMax));
    }
    void fn_80371664() { mUnkCBAC.clear(); }  // 0x80371664, emitted in GameTask.cpp; the use of the list is unknown

    static BattleTask* instance_;  // 0x8087F048

    // Inlined in CharaTask::UpdateSurrounded, the name is descriptive.
    HateStruct* GetHate() { return mHate; }
    // Inlined in ReplayBuffer::PlayHomingBullets and RestoreCurrent, the name is descriptive.
    HomingBullet& GetHomingBullet(int index) { return mHomingBullet[index]; }

    // Public: 0x803748E0 (GameTask), 0x80108424 (HateStruct) and other classes use the members directly.
    atn::static_vector<CharaTask*, 64> mTargets;            // +0x00048, the characters that can be aimed at
    int mHitId;                                          // +0x0014C, last number given out by GetHitId
    Bullet mBullet[BULLET_MAX];                          // +0x00150
    HomingBullet mHomingBullet[HOMING_BULLET_MAX];       // +0x0A150
    BetoModel mBetoModel[8];                             // +0x0BA50
    atn::D2A_Task* mReticleTask;                         // +0x0CB30
    int mReticleShown;                                   // +0x0CB34
    float mReticleTimer = 0.0f;                          // not in the game, only for DrawReticleLayouts
    atn::Vector2 mReticleStick;                          // +0x0CB38, stick of the frame before
    atn::Vector2 mReticlePrevStick;                      // +0x0CB40, the one before that
    atn::Vector2 mReticleCenter;                         // +0x0CB48, follows mReticleCenterGoal
    atn::Vector2 mReticleCenterGoal;                     // +0x0CB50
    int mArrowShown;                                     // +0x0CB58
    float mArrowAlpha;                                   // +0x0CB5C
    atn::D2A_Task* mReticleArrowTask;                    // +0x0CB60
    atn::Vector3 mArrowDirection;                        // +0x0CB64, 0, 0, 1
    atn::Vector3 mArrowGoalDirection;                    // +0x0CB70, 0, 0, 1
    atn::Texture mIconDamage;                    // +0x0CB7C, icon_damage.texture
    // The type is in LastWorld_tools.rso, whose debug symbols have it just before HateStruct.
    atn::static_vector<std::pair<float, int>, 8> mUnkCBAC;  // +0x0CBAC, UpdateUnkCBAC counts the second value down;
                                                            // nothing fills it
    HateStruct mHate[CHARA_MAX];                         // +0x0CBF0
    int mNewAttackerNum[CHARA_MAX];                      // +0x36290, characters that took this one of mHate as their
                                                         // new target in this frame; only counted
    int mCharaNum;                                       // +0x363B0, used elements of mHate
    int mUnk363B4;                                       // +0x363B4, counted down in each frame; nothing starts it
    int mUnk363B8;                                       // +0x363B8, only set by the constructor
    int mHateAttRange;                                   // +0x363BC, 40; 20 to 300 or 9999
    atn::EfpFile mChargeEfp;                             // +0x363C0, ef_sp004a2
    atn::EfpFile mChargeFullEfp;                         // +0x363CC, ef_sp004d2
    atn::EfpFile mChantStartEfp;                         // +0x363D8, ef_sp019a
    atn::EfpFile mChantEfp;                              // +0x363E4, ef_sp019b
    atn::EffFile mHitEff[3][7];                          // +0x363F0, by type and size of the hit (PlayHitEfp)
    atn::EfpFile mVanishEfp;                             // +0x364EC, ef_cm007
    atn::EfpFile mSplashEfp[3];                          // +0x364F8
    atn::EffFile mWeaponHitEff[5];                       // +0x3651C
    atn::EffFile mCriticalHitEff[5];                     // +0x36558
    atn::EffFile mConditionEndEff[3];                    // +0x36594
    atn::EfpFile mConditionEndEfp;                       // +0x365B8, ef_sp017h
    atn::EfpFile mGuardBreakEndEfp;                      // +0x365C4, ef_bs072h, when the guard break ends
    atn::EfpFile mArmsUsedUpEfp;                         // +0x365D0
    atn::EfpFile mDefenseDownStartEfp;                   // +0x365DC, ef_cm008
    atn::EfpFile mAttackMotionEfp[7];                    // +0x365E8
    atn::EfpFile mProtectorEfp[31];                      // +0x3663C
    int mDrawHateArrow;  // +0x367B0, 2; from GameTask::mHateArrowMode or mBirdViewHateArrowMode
    int mDrawHateNumber;                                 // +0x367B4
    boost::array<HateLine, CHARA_MAX> mHateLine;          // +0x367B8
    HateLineEff mHateLineEff;                            // +0x38978, 01a and 01b
    HateLineEff mHateLineAttackEff;                      // +0x38990, 03a and 03b
    HateLineEff mAttractHateLineEff;                     // +0x389A8, 07a and 07b
    int mIsHateLineWide;                                 // +0x389C0, argument of UpdateHateLines, always 0; else all
                                                         // lines are drawn thicker, as type 1, and do not grow
    atn::Texture mHateMove;                      // +0x389C4, hatemove.texture
    atn::EffFile mAimEff;                                // +0x389F4, ef_ui001; also the key of its effect (PlayAimEff)
    int mDrawAllFriendHateLines;                         // +0x38A00, also the lines to
                                                         // the friends that are not selected
    float mMorale;                                       // +0x38A04, 0 to mMoraleMax
    int mMoraleDebugMode;                                // +0x38A08
    float mMoraleMax;                                    // +0x38A0C, 120
    float mMoraleDownSpeed;                              // +0x38A10, 0.333
    float mMoraleSwordAttack;                            // +0x38A14, 80
    float mMoraleCrossbowAttack;                         // +0x38A18
    float mMoraleMagicAttack;                            // +0x38A1C, 80
    float mMoraleDefeat;                                 // +0x38A20, 20
    float mMoraleDamage;                                 // +0x38A24, 10
    float mMoraleReplay;                                 // +0x38A28, added to mMorale by BattleTask::AddReplayMorale
    float mMoraleAttractHate;                            // +0x38A2C, added to mMorale by AddAttractHateMorale
    float mMoraleWaitMin;                                // +0x38A30, "WaitMin"
    float mMoraleWaitMax;                                // +0x38A34, "WaitMax"
    float mMoraleHateUpBoost;                            // +0x38A38, 1.5
    float mMoraleHateDownBoost;                          // +0x38A3C, 1
    float mMoraleEnemyRatio;                             // +0x38A40, 1
    float mTensionAttack;                                // +0x38A44, 0.006
    float mTensionMagicAttack;                           // +0x38A48, 0.01
    float mTensionDefeat;                                // +0x38A4C, 0.05
    float mTensionDamage;                                // +0x38A50, 0.012
    float mTensionBoss;                                  // +0x38A54, 0.005
    atn::MindowsScopePtr mMindows;                       // +0x38A58, folder "Battle"
    AttackInfo mAttackInfo;                              // +0x38A5C
    atn::EfpFile mAttractHateChargeEfp;                  // +0x38AF4, ef_sp002a
    atn::EfpFile mAttractHateChargeEfp2;                 // +0x38B00, ef_bu044a
    atn::EfpFile mAttractHateStartEfp[3];                // +0x38B0C, ef_sp010a, ef_sp011a, ef_sp012a
    atn::EfpFile mAttractHateStartEfp2;                  // +0x38B30, ef_bu044d
    atn::EfpFile mAttractHateEfp;                        // +0x38B3C, ef_sp002d
    atn::EfpFile mAttractHateEfp2;                       // +0x38B48, ef_bu044b
    atn::EfpFile mAttractHateEndEfp;                     // +0x38B54, ef_sp002e
    atn::EfpFile mAttractHateEndEfp2;                    // +0x38B60, ef_bu044e
    atn::EfpFile mExplosionLevelEfp[3];                  // +0x38B6C, ef_sp017a, b, c
    atn::EfpFile mExplosionLevelEfp2[3];                 // +0x38B90, ef_sp017a, b, c
    atn::EfpFile mParalyzedEfp;                          // +0x38BB4, ef_sc003_01a
    atn::EfpFile mBetrayEfp;                             // +0x38BC0, ef_sc004a
    atn::EfpFile mBetrayEfp2;                            // +0x38BCC, ef_sc004a
    atn::EfpFile mStoneEfp;                              // +0x38BD8, ef_sc005a
    atn::EfpFile mPoisonEfp;                             // +0x38BE4, ef_sc035a
    atn::EfpFile mWeakPoisonEfp;                         // +0x38BF0, ef_sc010a
    atn::EfpFile mPiyoEfp;                               // +0x38BFC, ef_sc012
    atn::EfpFile mBetoEfp;                               // +0x38C08, ef_sc015
    atn::EfpFile mCurseEfp;                              // +0x38C14, ef_sc024
    atn::EfpFile mSilenceEfp;                            // +0x38C20, ef_sc030
    atn::EfpFile mGuardBreakEfp;                         // +0x38C2C, ef_sc031
    atn::EfpFile mSlipEfp;                               // +0x38C38, ef_sc038a
    atn::EfpFile mSleepEfp;                              // +0x38C44, ef_sc039
    atn::EfpFile mWarpEfp;                               // +0x38C50, ef_bs007a
    atn::EfpFile mHateEfp;                               // +0x38C5C, ef_uc067
    atn::EfpFile mTensionMaxEfp;                         // +0x38C68, ef_sc017
    int mUnk38C74;                                       // +0x38C74, only set by the constructor
    float mUnk38C78;                                     // +0x38C78, only set by the constructor
    float mUnk38C7C;                                     // +0x38C7C, only set by the constructor
    float mUnk38C80;                                     // +0x38C80, only set by the constructor
    float mUnk38C84;                                     // +0x38C84, only set by the constructor
    float mUnk38C88;                                     // +0x38C88, only set by the constructor
    float mUnk38C8C;                                     // +0x38C8C, 1, only set by the constructor
    BattlePower mBattlePower;                            // +0x38C90
    BattlePower mPrevBattlePower;                        // +0x38CA4, at the previous measurement
    BattlePower mBaseBattlePower;                        // +0x38CB8, at the last change of the situation
    SITUATION_TYPE mSituation;                           // +0x38CCC
    SITUATION_TYPE mPrevSituation;                       // +0x38CD0
    atn::static_deque<AttackLog, 32> mAttackLog;         // +0x38CD4
    int mDrawAttackLog;                                  // +0x391DC
    HelpData mHelpData[CHARA_MAX];                       // +0x391E0
    atn::Task* mReticleChara;                            // +0x3E2E0, owner of mReticleColli, if it is a character
    atn::Task* mReticleGimmick;                          // +0x3E2E4, owner of mReticleColli, if it is a gimmick
    atn::ColliBase* mReticleColli;                       // +0x3E2E8, compared with a ColliSphere in 0x80459F24
    int mReticleOnGimmick;                               // +0x3E2EC
    int mReticleOnEnemy;                                 // +0x3E2F0
    atn::D2A_Task* mHpUpTask;                            // +0x3E2F4
    int mHpUpAmount;                                     // +0x3E2F8
    float mAimEffAlpha;                                  // +0x3E2FC, 0.1
    int mAimEffState;                                    // +0x3E300, AIM_EFF_, effect of BattleTask::PlayAimEff
    atn::Color mAimEffColor;                             // +0x3E304, 1, 1, 1, 0
    atn::static_vector<SurroundInfo, 4> mSurroundMarks;  // +0x3E314
    atn::EfpFile mSurroundEfp[2][3];                     // +0x3E348, ef_ui018a, b, c, ef_ui008a, b, c
    int mDrawPick;                                       // +0x3E390, "DrawPick"
    int mFilesRequested;                                 // +0x3E394, the files of LoadBattleResource are requested
    CharaTask* mSPAttacker;                              // +0x3E398
    int mDisableSP;                                      // +0x3E39C
    float mReticleBlur;                                  // +0x3E3A0, 4
    float mReticleCenterLerp;                            // +0x3E3A4, 0.1
    float mReticleCenterOfs;                             // +0x3E3A8, 6
    unsigned char mUnk3E3AC[4];                          // +0x3E3AC, never used
};

#endif  // BATTLETASK_H
