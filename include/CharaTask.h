#pragma once
#ifndef CHARATASK_H
#define CHARATASK_H

#include "AttackInfo.h"
#include "CharaAIData.h"
#include "CharaFaceControl.h"
#include "CharaMotionCommand.h"
#include "CharaPointMove.h"
#include "CharaSightControl.h"
#include "CharaStatus.h"
#include "GameScene.h"
#include "MotionId.h"
#include "atn/MathConstant.h"
#include "atn/ColliCapsule.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/LH_MotionSet.h"
#include "atn/LipSyncControl.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/SimpleVector.h"
#include "atn/SoundHandle.h"
#include "atn/Sphere.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "boost/array.h"
#include "boost/function.h"
#include "db/CharaParam.h"
#include "db/Item.h"
#include <boost/scoped_ptr.hpp>

namespace db {
struct AITable;
}

class Em302Kraken;
class EnemyQuarkStand;
class ChaserGuard;
struct Arms;
struct EquipParam;
struct CharaParam;
class EquipItemData;
class GameUI;
class GimmickCommon;
class Np131LivingArmor;
class Protector;
class SteerVehicle;
struct SkillEffect;

namespace atn {
class ColliBase;
class CsvTab;
class MindowsFolder;
class ModelMaterialSet;
class Motion;
class Texture;
struct ModelNodeCallbackContext;
class NodeChunk;
}  // namespace atn

namespace chr {
class ControlBase;
}

namespace db {
struct CharaIdTable;
struct VoiceTable;
struct MotionSpeed;
struct Item;
struct Skill;
}

namespace gmk {
class Cannonball;
}

// sizeof 0x1428 (operator new(0x1428) at 0x8042D140, 0x80431458 and 0x8043E134); the last
// member ends at 0x1424. Constructor 0x801354B4, destructor 0x80136138, vtable 0x8077C468.
// Base: atn::Task. No secondary vtable.
//
// Virtual names come from LastWorld_tools.rso. Its 28 undefined CharaTask symbols between
// __dt and UpdateCollision are the 28 out-of-line slots in exact reverse vtable order.
// Inline slots keep neutral names; a name in brackets is the RSO method that fits the signature and the callers.
// The slots with a body here are weak in the game and sit in the first file that needs them (most of them in
// BattleCharaTask.cpp).
class CharaTask : public atn::Task {
public:
    // Values of mLoadState. Names descriptive.
    enum { LOAD_STATE_NONE = 0, LOAD_STATE_MODEL = 1, LOAD_STATE_MOTIONS = 2, LOAD_STATE_READY = 3 };
    // Values of GetAttackedSpecialType: how the last enemy is finished off, also mKind of chr::ControlAttackLastOne and
    // chr::ControlDamageLastOne. Names descriptive. The others only differ in the motions: 9 uses CH_ATS09_00
    // and CH_DDS09_00, 10 and 12 use CH_ATS09_01, CH_DDS09_00 and CH_DMA12.
    enum {
        ATTACKED_SPECIAL_ZAN_GURG = 8,
        ATTACKED_SPECIAL_THROWN_AWAY = 11  // motions CH_ATS09_02 and CH_DDS09_02
    };
    // Places in mBaseMotions, for SetBaseMotion and GetBaseMotions. Names descriptive, from the motions that
    // SetCommonMotions and ChangeArms put there and from the code that plays them.
    enum {
        BASE_MOTION_WAIT = 0,
        BASE_MOTION_WALK = 1,      // 1 to 3 also set mMotionSpeeds
        BASE_MOTION_SLOW_RUN = 2,  // 「小走り」
        BASE_MOTION_RUN = 3,
        BASE_MOTION_CROUCH = 4,
        // At a wall: LOW behind a low one, FORWARD if the character looks along mHideDirection (mHideForward).
        BASE_MOTION_HIDE_LOW_FORWARD = 5,
        BASE_MOTION_HIDE_LOW_BACK = 6,
        BASE_MOTION_HIDE_HIGH_FORWARD = 7,
        BASE_MOTION_HIDE_HIGH_BACK = 8,
        BASE_MOTION_HIDE_LOW_MOVE_FORWARD = 9,
        BASE_MOTION_HIDE_LOW_MOVE_BACK = 10,
        BASE_MOTION_HIDE_HIGH_MOVE_FORWARD = 11,
        BASE_MOTION_HIDE_HIGH_MOVE_BACK = 12,
        BASE_MOTION_HIDE_LOW_SIDE_FORWARD = 13,  // looks around the end of the wall (SetHideSide)
        BASE_MOTION_HIDE_LOW_SIDE_BACK = 14,
        BASE_MOTION_HIDE_HIGH_SIDE_FORWARD = 15,
        BASE_MOTION_HIDE_HIGH_SIDE_BACK = 16,
        BASE_MOTION_HIDE_OVER_FORWARD = 17,  // looks over the wall, CharaPointMove::HIDE_SIDE_OVER
        BASE_MOTION_HIDE_OVER_BACK = 18,
        BASE_MOTION_ATTACK = 19,
        BASE_MOTION_ATTACK_2 = 20,      // the other one of the two that alternate
        BASE_MOTION_DASH_ATTACK = 21,   // chr::ControlDashAttack
        BASE_MOTION_JUMP_ATTACK = 22,   // 「飛び攻撃」, never read
        BASE_MOTION_VAULT_ATTACK = 23,  // 「乗り越え斬り」, chr::ControlJumpAttack
        BASE_MOTION_HIDE_ATTACK = 24,   // 「壁張り付き攻撃」, attack out of a hiding place
        BASE_MOTION_GUARD = 25,
        BASE_MOTION_GUARD_DAMAGE = 26,        // a hit against the guard, chr::ControlGuard
        BASE_MOTION_GUARD_WALK_FORWARD = 27,  // sets mGuardMotionSpeed
        BASE_MOTION_GUARD_WALK_BACK = 28,
        BASE_MOTION_GUARD_WALK_LEFT = 29,
        BASE_MOTION_GUARD_WALK_RIGHT = 30,
        BASE_MOTION_NUM = 31
    };
    // Bits of mSkillEffectFlags, BufferedSkill::mFlags and the result of GetSkillBuffFlags: what the skills do that
    // work on the character. Names descriptive. SkillEffectManager has one group of effects for each.
    enum {
        SKILL_EFFECT_HEAL = 1,
        SKILL_EFFECT_ENEMY_CIRCLE = 2,
        SKILL_EFFECT_SUPPORT = 4,
        SKILL_EFFECT_ATTACK_UP = 8,
        SKILL_EFFECT_HASTE = 0x10,
        SKILL_EFFECT_ATTRIBUTE_FIRE = 0x20,     // the weapon has the attribute of a circle
        SKILL_EFFECT_ATTRIBUTE_ICE = 0x40,
        SKILL_EFFECT_OWN_AURA = 0x80,           // db::Skill::FLAG_AURA of the character itself
        SKILL_EFFECT_AURA = 0x100,              // the same of another character
        SKILL_EFFECT_ATTRIBUTE_HOLY = 0x200,
        SKILL_EFFECT_ATTRIBUTE_FOREST = 0x400,
        SKILL_EFFECT_REFLECT_SHOTS = 0x800,
        SKILL_EFFECT_STRONG_ATTRIBUTE = 0x1000
    };
    // Bits of mCharaFlags. Names descriptive except for "invincible", a debug label. The other bits are not clear.
    enum {
        CHARA_FLAG_ABOVE_ZERO = 0x2,             // does not go below the height 0
        CHARA_FLAG_INVINCIBLE = 0x4,
        CHARA_FLAG_HIDDEN = 0x8,
        CHARA_FLAG_CONTROL_LOCK = 0x10,          // see SetControlLock
        CHARA_FLAG_NEAR = 0x20,                  // near enough for exact movement
        CHARA_FLAG_DOUBLE_SPEED = 0x40,          // the player runs twice as fast
        CHARA_FLAG_STEEP = 0x80,                 // the ground is steep, the character is slower
        CHARA_FLAG_EDGE = 0x100,                 // at an edge, StartOttotto or StartFallDead follows
        CHARA_FLAG_PASS_WALLS = 0x200,           // moves without a test for walls
        CHARA_FLAG_SURVIVE_WATER = 0x400,        // a fall into water does not defeat it
        CHARA_FLAG_UNTARGETABLE = 0x2000,
        CHARA_FLAG_ONE_MOTION_SET = 0x4000,      // mMotionSetEx is not loaded
        CHARA_FLAG_EXPLOSION_A = 0x20000,        // has touched something that explodes: SKILL_ID_ELECTRIC_SHOCK
        CHARA_FLAG_EXPLOSION_B = 0x40000,        // the same skill
        CHARA_FLAG_REINFORCE = 0x80000,          // comes back at a ReinforcePoint
        CHARA_FLAG_EXPLOSION_C = 0x100000,       // SKILL_ID_FLOATING_MINE
        CHARA_FLAG_SWIM = 0x200000,
        CHARA_FLAG_OTHER_SIDE = 0x400000,        // a shot treats it as one of the other side
        CHARA_FLAG_BOSS_LEVEL = 0x800000,        // a ReinforcePoint has added the level of a boss
        CHARA_FLAG_NO_SLIP = 0x1000000,
        CHARA_FLAG_NO_ATTRACT_HATE = 0x2000000,
        CHARA_FLAG_NO_WATER = 0x4000000,         // has no motion for water
        CHARA_FLAG_DUCK_PASS_WALLS = 0x8000000,  // CHARA_FLAG_PASS_WALLS during ControlDuckUnderA
        CHARA_FLAG_REINFORCE_LEVEL = 0x10000000  // a ReinforcePoint has added 8 levels
    };
    // Place of the current skill, sizeof 0x1C. GameUI::UpdateScreen reads it through a getter that returns the whole.
    // The type name is in LastWorld_tools.rso, whose debug symbols have it directly before the type of mControl.
    struct ProgramAction {
        ProgramAction() : mStart(0.0f, 0.0f, 0.0f), mTarget(0.0f, 0.0f, 0.0f), mRadius(0.0f) {}

        atn::Vector3 mStart;  // +0x00, own position when it starts
        atn::Vector3 mTarget;  // +0x0C
        float mRadius;        // +0x18, radius (mEffect.mRadius of the skill)
    };

    // One sphere of mDamageSpheres. sizeof 0x14, constructor 0x80148990.
    struct DamageSphere {
        // Bits of mFlags. Names descriptive, from IsGuardSphere in BattleTask.cpp.
        enum {
            FLAG_NO_ATTACK = 1,     // attacks do not hit it
            FLAG_NO_MAGIC = 2,      // magic does not hit it
            FLAG_NO_SLASH = 4,      // db::SKILL_ID_SLASH does not hit it
            FLAG_NO_TARGET = 8      // nobody aims at it
        };
        DamageSphere() : mFlags(0), mPosition(atn::Vector3(0.0f, 0.0f, 0.0f)), mRadius(5.0f) {}

        atn::Sphere GetSphere() const {
            atn::Sphere sphere;
            sphere.mCenter = mPosition;
            sphere.mRadius = mRadius;
            return sphere;
        }
        int mFlags;              // +0x00
        atn::Vector3 mPosition;  // +0x04
        float mRadius;           // +0x10
    };

    // sizeof 0x08, filled from AttackInfo +0x34 and +0x38 when damage is taken.
    struct DamageInfo {
        DamageInfo() {}
        DamageInfo(int hitId, int time) : mHitId(hitId), mTime(time) {}  // 0x8015115C

        int mHitId;  // +0x00
        int mTime;   // +0x04, timer
    };

    // sizeof 0x14.
    struct BufferedSkill {
        BufferedSkill() : mSkill(0), mSourceSkill(0), mCount(0), mFlags(0), mIsNotTarget(0), mChara(0) {}
        BufferedSkill(const db::Skill* skill, const db::SkillBase* sourceSkill, int count, unsigned short flags,
                      bool isNotTarget, CharaTask* chara)
            : mSkill(skill), mSourceSkill(sourceSkill), mCount(count), mFlags(flags), mIsNotTarget(isNotTarget),
              mChara(chara) {}

        const db::Skill* mSkill;  // +0x00
        const db::SkillBase* mSourceSkill;  // +0x04, an item or a skill, used instead of mSkill if set (0x80045648)
        int mCount;               // +0x08
        unsigned short mFlags;    // +0x0C
        bool mIsNotTarget;        // +0x0E, mChara did not aim at this character
        CharaTask* mChara;        // +0x10, who used it
    };

    // sizeof 0x08.
    struct SurroundChara {
        SurroundChara() : mAngle(0.0f), mChara(0) {}
        SurroundChara(float angle, CharaTask* chara) : mAngle(angle), mChara(chara) {}

        float mAngle;       // +0x00
        CharaTask* mChara;  // +0x04
    };

    // sizeof 0x14, argument of CharaTask::StartAttractHate. The type name is in LastWorld_tools.rso, whose
    // debug symbols have it at the place of mAttractHateParam.
    struct AttractHateParam {
        AttractHateParam() : mUnk00(0.0f), mKeepTime(0.0f), mDecayTime(0.0f), mAttackedDelay(0.0f), mStartTime(0) {}

        float mUnk00;     // +0x00, 1 for a player, goes to CharaStatus::mUnk20 and mUnk24, which are never read
        float mKeepTime;  // +0x04, from HateParam::mKeepFrame, runs before mDecayTime
        float mDecayTime;  // +0x08, from HateParam::mDecayFrame
        float mAttackedDelay;  // +0x0C, Config mHateAttackedDelayFrame
        int mStartTime;  // +0x10, GameTask::mPlayTime at the start
    };

    CharaTask(atn::Task* parent, int type, int charaId);

    virtual ~CharaTask();                                                   // slot 0  0x80136138
    virtual bool Query() { return IsLoading() == 0; }  // slot 1 0x8017CB74
    // Slots 2 to 4 (Execute, Draw and DeleteCallBack) are the empty functions of atn::Task.
    virtual int CalcMatrixStackCallbackSub(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                                           const atn::ModelNodeCallbackContext& context) {  // slot 5 0x800EF3E0
        return 0;
    }
    virtual void UpdateCollision();                                         // slot 6  0x80147B04
    virtual void ControlMotion();                                           // slot 7  0x801437D0
    virtual void UpdateMotionCallback() {}  // slot 8 0x800EF3DC, name in LastWorld_tools.rso
    virtual void AnalyzePointUserData(const char* data, const GameScene* scene);  // slot 9  0x801388B8
    virtual void SetMindows(atn::MindowsFolder* folder);                    // slot 10 0x8014BDB0
    // slot 11 0x8013C564: speed is how far the stick is pushed, up to 0.4 the character stands
    virtual void ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    virtual void SetEnableExtraColli(int enable) {}  // slot 12 0x800EF3D8
    virtual void Damaged(AttackInfo& info, int unused);                     // slot 13 0x801513D0
    virtual void DamagedSub(AttackInfo& info);                              // slot 14 0x80152A20
    virtual void SetDead();                                                 // slot 15 0x80152D10
    virtual void ClearConditionEffect();                                    // slot 16 0x80153004
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                  const atn::Vector3& direction) const;     // slot 17 0x80152A24
    virtual void InitDamageSphere();                                        // slot 18 0x80148340
    virtual void UpdateDamageSphere();                                      // slot 19 0x801489CC
    // slot 20 0x800EF394, name in LastWorld_tools.rso
    virtual atn::Vector3 GetChantCountPos() const { return mPosition + atn::Vector3(0.0f, 20.0f, 0.0f); }
    virtual void SetComboParam(CharaTask* attacker);                        // slot 21 0x801501F0
    virtual float GetBetobetoScale() { return 1.0f; }  // slot 22 0x800EF38C, name in LastWorld_tools.rso
    virtual atn::Vector3 GetTargetPosition(int kind) const;                 // slot 23 0x80138D70
    virtual int GetAttackedSpecialType(CharaTask* attacker) { return 0; }  // slot 24 0x800E8FAC
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker) {}  // slot 25 0x800E8FB4
    virtual float GetSpecialAttackLimit() { return 25.0f; }  // slot 26 0x800E8FA4
    virtual void StartMountle(const atn::Vector3& direction);               // slot 27 0x80155494
    virtual int IsAttackingFrame() const;                                   // slot 28 0x80158D60
    virtual void StartGuarded(int noPush);                                  // slot 29 0x8015DBC8
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x801606DC
    virtual void StartAppearEnd(int motionNo, float frame);                 // slot 31 0x80160F54
    virtual void StartBombDead();                                           // slot 32 0x80168FCC
    virtual void StartDropDown(const atn::Vector3& velocity);               // slot 33 0x80169C0C
    virtual float GetConditionEffScale() const { return 1.0f; }  // slot 34 0x800EF2AC
    virtual atn::Vector3 GetConditionEffOffset() const { return atn::constant::VEC3_ZERO; }  // slot 35 0x800EF370
    virtual void PlayModelEfp();                                            // slot 36 0x80176B68
    virtual void StopModelEfp(unsigned int stop);                           // slot 37 0x80176D2C
    // slot 38 0x800EF368, 140 degrees, name in LastWorld_tools.rso
    virtual float GetSurroundZocAngle() const { return 2.443461f; }
    virtual bool GetMagicApplyPosRot(atn::Vector3& position, atn::Vector3& rotation) {  // slot 39 0x8017CB6C
        return false;
    }
    // slot 40 0x80041A20: an ATTACK_BONUS_ in place of the usual one, or -1
    virtual int GetOverrideAttackBonus(int kind, const CharaTask* target) const { return -1; }
    // slot 41 0x800EF324, name in LastWorld_tools.rso
    virtual atn::Vector3 GetPopupDefaultPos() { return mPosition + atn::Vector3(0.0f, 15.0f, 0.0f); }
    virtual bool GetWallSlashTarget(atn::Vector3& target) const { return false; }  // slot 42 0x800EF31C
    virtual boost::function<void()> GetSpecialWallSlashFunc(CharaTask* chara) {  // slot 43 0x800EF310
        return 0;
    }
    virtual bool HasWeakPoint(wchar_t* name) const;                         // slot 44 0x8017B0F8
    virtual bool EnableCharaInfo(atn::ColliBase* colli) const { return true; }  // slot 45 0x800EF308
    virtual void DrawCountDownUI(GameUI* ui) {}  // slot 46 0x800EF304
    virtual bool IsEnableKyoro() const;                                     // slot 47 0x8017BC58
    // slot 48 0x800EF2F0, name in LastWorld_tools.rso
    virtual atn::Vector3 GetTacViewPosition() const { return mPosition; }
    // slot 49 0x8017BDDC
    virtual void GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const;
    virtual atn::Vector3 GetMeteorCameraTargetPosition(float rotationY) const;  // slot 50 0x8017C4C4
    // slot 51 0x800EF2B4
    virtual float GetMeteorCameraAddScale() const { return (GetConditionEffScale() - 1.0f) * 0.7f; }
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x8017C52C
    // slot 53 0x800EF270
    virtual float GetKagenuiCameraAddScale() const { return (GetConditionEffScale() - 1.0f) * 0.5f; }
    // slot 54 0x800EF080
    virtual float GetKagenuiTargetRotate(const atn::Vector3& direction) const {
        return atn::GetRotationFromDirection(direction).y;
    }

    // Values of mCtrlModeSub while mCtrlMode is CONTROL_MODE_PROGRAM: what the control object does. The names follow
    // the classes of chr/ (names from the RTTI) whose constructors set the value; several classes can share one.
    enum {
        CTRL_SUB_SWAT_TURN = 0,                 // ControlSwatTurn
        CTRL_SUB_COVER_SLIP = 1,                // ControlCoverSlip
        CTRL_SUB_DIVE = 2,                      // ControlDive, ControlBackStep, ControlWarp, ControlDiveIntoWater
        CTRL_SUB_MOUNTLE = 3,                   // ControlMountle
        CTRL_SUB_ATTACK = 4,                    // ControlAttack
        CTRL_SUB_ATTACK_NEXT = 5,               // ControlAttackNext
        CTRL_SUB_DASH_ATTACK = 6,               // ControlDashAttack
        CTRL_SUB_JUMP_ATTACK = 7,               // ControlJumpAttack, ControlJumpAttack2
        CTRL_SUB_SWAP_ATTACK = 8,               // ControlSwapAttack
        CTRL_SUB_MULTI_ATTACK = 9,              // ControlMultiAttack, ControlSideWallAttack
        CTRL_SUB_GUARD_COUNTER = 10,            // ControlGuardCounter
        CTRL_SUB_WALL_SLASH = 11,               // ControlWallSlash
        CTRL_SUB_ATTACK_SETUP = 12,             // ControlAttackSetup
        CTRL_SUB_CHARGE = 13,                   // ControlCharge
        CTRL_SUB_CHARGE_ATTACK = 14,            // ControlChargeAttack, HighJumpAttack, QuarkSeirenAttack, ZanTackle
        CTRL_SUB_WALL_UP = 15,                  // ControlWallUp
        CTRL_SUB_WALL_DOWN = 16,                // ControlWallDown
        CTRL_SUB_CAUGHT = 17,                   // ControlCaught
        CTRL_SUB_RELEASE = 19,                  // ControlRelease
        CTRL_SUB_GUARD = 20,                    // ControlGuard
        CTRL_SUB_GUARDED = 21,                  // ControlGuarded
        CTRL_SUB_DAMAGE = 22,                   // ControlDamage, ControlGuarded
        CTRL_SUB_KNOCKDOWN = 23,                // ControlKnockdown
        CTRL_SUB_DUCK_UNDER_A = 24,             // ControlDuckUnderA
        CTRL_SUB_DUCK_UNDER_B = 25,             // ControlDuckUnderB
        CTRL_SUB_DUCK_JOIST = 26,               // ControlDuckJoist
        CTRL_SUB_GET_UP = 27,                   // ControlGetUp
        CTRL_SUB_REVIVAL = 28,                  // ControlRevival, ControlRevivalSkelton
        CTRL_SUB_CHANT = 29,                    // ControlChant
        CTRL_SUB_MAGIC = 30,                    // ControlMagic
        CTRL_SUB_MAGIC_END = 31,                // ControlMagicEnd
        CTRL_SUB_CANNON_LIFT = 32,              // ControlCannonLift
        CTRL_SUB_CANNON_TARGET = 33,            // ControlCannonTarget
        CTRL_SUB_CANNON_THROW = 34,             // ControlCannonThrow
        CTRL_SUB_APPEAR = 35,                   // ControlAppear, ControlAppearSkelton, ControlAppearCoffin
        CTRL_SUB_APPEAR_END = 36,               // ControlAppearEnd
        CTRL_SUB_USE_SKILL = 37,                // ControlUseSkill
        CTRL_SUB_ONE_MOTION = 39,               // ControlOneMotion, ControlOneMotionTarget, ControlOneMotionTransition
        CTRL_SUB_ALLEY_WAY = 40,                // ControlAlleyWay
        CTRL_SUB_CONSTRICT = 41,                // ControlConstrict
        CTRL_SUB_BUMP_HEAD = 42,                // ControlBumpHead
        CTRL_SUB_STEP_ON = 43,                  // ControlStepOn
        CTRL_SUB_THROUGH_ROPE = 44,             // ControlThroughRope
        CTRL_SUB_JUMP = 45,                     // ControlJump, ControlGuardMountle, ControlWallMountle
        CTRL_SUB_ATTRACT_HATE = 46,             // ControlAttractHateCharge
        CTRL_SUB_DETECT = 47,                   // ControlDetect, ControlDetectHateAtt
        CTRL_SUB_STONE = 48,                    // ControlCdnStone
        CTRL_SUB_RESTORE_STONE = 49,            // ControlCdnRestoreStone
        CTRL_SUB_PARALYZED = 50,                // ControlCdnParalyzed
        CTRL_SUB_RESTORE_PARALYZED = 51,        // ControlCdnRestoreParalyzed
        CTRL_SUB_BETRAY_SHADE = 52,             // ControlCdnBetray, with COND_SHADE
        CTRL_SUB_BETRAY_CHARM = 53,             // ControlCdnBetray, with COND_CHARM
        CTRL_SUB_PIYO = 54,                     // ControlCdnPiyo
        CTRL_SUB_RESTORE_PIYO = 55,             // ControlCdnRestorePiyo
        CTRL_SUB_PSYCHO = 56,                   // ControlCdnPsycho
        CTRL_SUB_RESTORE_PSYCHO = 57,           // ControlCdnRestorePsycho
        CTRL_SUB_CLIFFHANG = 58,                // ControlCliffhang
        CTRL_SUB_FALL_DEAD = 59,                // ControlFallDead
        CTRL_SUB_SITTING = 61,                  // ControlSitting
        CTRL_SUB_SWAP_POS = 63,                 // ControlSwapPos
        CTRL_SUB_AVOID = 64,                    // ControlAvoid
        CTRL_SUB_ABSORBED = 65,                 // ControlAbsorbed
        CTRL_SUB_STICK_SWORD_SP = 67,           // ControlStickSwordSp, from the cast in IsControlEnd
        CTRL_SUB_PUSHED_DOWN = 68,              // ControlPushedDown
        CTRL_SUB_PUSHED_AVOID = 69,             // ControlPushedAvoid
        CTRL_SUB_STOOL = 71,                    // ControlStool
        CTRL_SUB_THRUST = 75,                   // ControlThrust
        CTRL_SUB_THRUST_FOR_CRAB = 76,          // ControlThrustForCrab
        CTRL_SUB_THRUST_FOR_KRAKEN = 77,        // ControlThrustForKraken
        CTRL_SUB_THRUST_FOR_COCOON = 79,        // ControlThrustForCocoon
        CTRL_SUB_THRUST_FOR_GHOUL = 81,         // ControlThrustForGhoul
        CTRL_SUB_STICK_BY_QUARK = 83,           // ControlStickByQuark
        CTRL_SUB_LADDER = 84,                   // ControlLadder
        CTRL_SUB_STAGGER = 85,                  // ControlStagger
        CTRL_SUB_TURN_QUADRUPED = 86,           // ControlTurnQuadruped
        CTRL_SUB_DRAGGING_START = 87,           // ControlDraggingStart
        CTRL_SUB_DRAGGED_START = 88,            // ControlDraggedStart
        CTRL_SUB_DRAGGED = 89,                  // ControlDragged
        CTRL_SUB_DROP_DOWN = 90,                // ControlDropDown
        CTRL_SUB_COFFIN_OPENING = 91,           // ControlGmkCoffinOpening
        CTRL_SUB_COFFIN_OPEN = 92,              // ControlGmkCoffinOpen
        CTRL_SUB_COFFIN_GET_UP = 93,            // ControlGmkCoffinGetUp
        CTRL_SUB_TRAP_BAT = 94,                 // ControlGmkTrapBat
        CTRL_SUB_BREAK_ARMOR = 95,              // ControlGmkBreakArmor
        CTRL_SUB_LOOK_AROUND = 96,              // ControlLookAround
        CTRL_SUB_OTTOTTO = 97,                  // ControlOttotto
        CTRL_SUB_SHOOT = 98,                    // ControlShoot
        CTRL_SUB_SLIP = 99,                     // ControlSlip
        CTRL_SUB_CHASE_CAUGHT = 100,            // ControlChaseCaught
        CTRL_SUB_CHASE_HELD = 101,              // ControlChaseHeld
        CTRL_SUB_CHASE_RELEASE = 102,           // ControlChaseRelease
        CTRL_SUB_CHASE_ASSIST = 103,            // ControlChaseAssist
        CTRL_SUB_CHASE_FOLLOW = 104,            // ControlChaseFollow
        CTRL_SUB_CHASE_HOLD = 105,              // ControlChaseHold, ControlChaseCatch, ControlChaseReleased
        CTRL_SUB_SLEEP = 106,                   // ControlCdnSleep
        CTRL_SUB_RESTORE_SLEEP = 107,           // ControlCdnRestoreSleep
        CTRL_SUB_CLIMB_DECK = 108,              // ControlClimbDeck
        CTRL_SUB_MAT_HOLD_GUARD = 109,          // ControlMatHoldGuard, inferred: its constructor is removed
        CTRL_SUB_MAT_HOLD = 110,                // ControlMatHold, ControlMatHoldPre
        CTRL_SUB_MAT_HOLD_DAMAGE = 111,         // ControlMatHoldDamage
        CTRL_SUB_MAT_HOLD_RELEASE = 112,        // ControlMatHoldRelease
        CTRL_SUB_THROWN = 113,                  // ControlThrown, CaughtSkelton, ThrownSkelton, ThrownBreakSkelton
        CTRL_SUB_THROWN_AWAY = 114,             // ControlThrownAway
        CTRL_SUB_THROWN_AVOID = 115,            // ControlThrownAvoid
        CTRL_SUB_THREAD_CATCH = 116,            // ControlThreadCatch
        CTRL_SUB_THREAD_CATCH_2 = 117,          // ControlThreadCatch, second part
        CTRL_SUB_THREAD_DEAD = 118,             // ControlThreadDead
        CTRL_SUB_THREAD_RELEASE = 119,          // ControlThreadRelease
        CTRL_SUB_CRAWLING = 120,                // ControlCrawling
        CTRL_SUB_RIDE = 121,                    // ControlRide
        CTRL_SUB_BOUND_SHADE = 122,             // ControlBoundShade
        CTRL_SUB_JUMP_AT = 123,                 // ControlJumpAt
        CTRL_SUB_GRAPPLE = 124,                 // ControlGrapple
        CTRL_SUB_GRAPPLED = 125,                // ControlGrappled
        CTRL_SUB_GRAPPLE_THROWN = 126,          // ControlGrappleThrown
        CTRL_SUB_GRAPPLED_THROW = 127,          // ControlGrappledThrow
        CTRL_SUB_HIT_BACK_BULLET = 128,         // ControlHitBackBullet
        CTRL_SUB_BREAK_OPEN = 129,              // ControlBreakOpen
        CTRL_SUB_ABSORBED_HP = 130,             // ControlAbsorbedHP
        CTRL_SUB_ABSORBED_HP_RELEASED = 131,    // ControlAbsorbedHPReleased
        CTRL_SUB_OVERDRIVE = 132,               // ControlOverdrive
        CTRL_SUB_CLIFFHANG_ZAN_GURG = 133,      // ControlCliffhangZanGurg
        CTRL_SUB_END_CLIFFHANG_ZAN_GURG = 134,  // ControlEndCliffhangZanGurg
        CTRL_SUB_STICK_ZAN_GURG_STAND = 135,    // ControlStickZanGurgStand
        CTRL_SUB_STICK_ZAN_GURG_CLIFF = 136,    // ControlStickZanGurgCliff
        CTRL_SUB_THRUST_FOR_QUARK_STAND = 137,  // ControlThrustForQuarkStand
        CTRL_SUB_RIDE_BEAST = 138,              // ControlRideBeast
        CTRL_SUB_REFLECT_LASER = 140,           // ControlReflectLaser
        CTRL_SUB_ATTACK_LAST_ONE = 141,         // ControlAttackLastOne
        CTRL_SUB_DAMAGE_LAST_ONE = 142,         // ControlDamageLastOne
    };
    // Values of mActionMode, names descriptive from BattleCharaTask::ExecActionModeNpc and ControlButtons (which ends
    // the conditions stone and paralysis for 3 and 4; nothing sets these two). The enemies have more of them, from 6 on.
    enum {
        ACTION_MODE_NORMAL = 0,
        ACTION_MODE_ATTACK = 1,
        ACTION_MODE_DEAD = 2,          // ControlDead
        ACTION_MODE_STONE = 3,
        ACTION_MODE_PARALYZED = 4,
        ACTION_MODE_ATTACK_SETUP = 5   // chr::ControlAttackSetup
    };
    // Values of mType, names descriptive: from the constructors of the classes (NpcTask, EnemyTask, GmkChara) and from
    // PlayerManager and GameScene, which make a PlayerTask of both kinds. 4 only appears in IsNpc, together with 1.
    enum { TYPE_PLAYER = 0, TYPE_NPC = 1, TYPE_ENEMY = 2, TYPE_FRIEND = 3, TYPE_GIMMICK = 5 };
    // Name and scope from the RTTI at 0x80190728 (boost::_bi::value<CharaTask::CONTROL_MODE>);
    // the enumerator names are descriptive. Values of mCtrlMode, debug label "ctrlMode" (0 to 10).
    enum CONTROL_MODE {
        CONTROL_MODE_NONE = 0,         // stands still
        CONTROL_MODE_PLAYER = 1,       // the stick and the buttons
        CONTROL_MODE_AI = 2,           // the scripts of AIManager
        CONTROL_MODE_ACTION = 3,       // the actions of the class itself (mActionMode), only enemies
        CONTROL_MODE_QUADRUPED = 4,    // QuadrupedTask, in place of CONTROL_MODE_AI
        CONTROL_MODE_LOCK = 5,         // the player stands still during a message or a choice
        CONTROL_MODE_PROGRAM = 6,      // mControl, see mCtrlModeSub
        CONTROL_MODE_POINT_MOVE = 7,   // mPointMove
        CONTROL_MODE_EVENT = 8,        // Event::Actor
        CONTROL_MODE_MOTION = 9,       // stands still and keeps the motion that somebody has set
        CONTROL_MODE_AUGUR = 10        // gmk::Augur, not even the movement is calculated
    };

    // Methods of CharaTask.cpp, by address; const only where the body shows it is possible. A real name is given where
    // the RSO has one; the names of EquipArms, ChangeArms and StartCharge are inferred from their signatures and
    // bodies. Counts are callers in the game.
    void ControlAction();                                // 0x80139560, moves the character
    // 0x80138E1C, name descriptive: starts one of the motions CH_PSN_RAND00 to CH_PSN_RAND03 at random
    int StartRandomWaitMotion(int upperBody);
    // The movement that the AI wants: how far the stick would be moved, the rotation and a factor for the speed.
    int CalcAIMovement(float* length, atn::Vector3* rotation, float* speed);  // 0x8013A4E8, name descriptive
    void UpdateProgramControl();  // 0x8013A258, name descriptive
    void LoadRequest(const char* name);                  // reads the character file with this name
    // The steps of IsLoading: each reads some lines of the character file.
    void ParseModelFile();  // 0x801371AC, name descriptive
    void ParseModelLod();  // 0x80137B78, name descriptive: only the MODEL_LOD lines
    // 0x80137E68, name descriptive: the rest of a MODEL line
    void ParseModelAttributes(atn::Model* model, atn::CsvTab* csv);
    void ParseOptionParts();  // 0x80137FC0, name descriptive
    void ParseMotionFile();  // 0x80138528, name descriptive
    // 0x80148CC4, name descriptive
    void CalcMatrixStackCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                                 const atn::ModelNodeCallbackContext& context);
    int IsLoading();                                     // 0x8013655C, not 0 while loading; Query is its negation
    // 0x8013CB68, name descriptive: moves in the direction it looks and turns mRotation to `targetRotation`
    void MoveWithTurn(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara);
    // The same movement while mLookTarget is set: the direction of the steps and the rotation are separate.
    void MoveLockOn(float speed, const atn::Vector3& targetRotation, float moveSpeed);  // 0x80140588, name descriptive
    void StopMove();  // 0x801446F0, name descriptive
    // 0x80141674, name descriptive
    void MoveAlongHideWall(float speed, const atn::Vector3& targetRotation, float moveSpeed);
    // 0x801426A4, name descriptive: moves in `targetRotation` at once and leaves mRotation as it is
    void MoveWithoutTurn(float speed, const atn::Vector3& targetRotation, float moveSpeed);
    // 0x80144710, name in LastWorld_tools.rso, likely this one: position and rotation to the matrix of mModel
    void CalcBaseMatrix();
    // 0x80144F4C, name descriptive
    void SetDissolveEffect(float top, float bottom, int flags, const atn::Texture* texture);
    void SetBrightness(int brightness);  // 0x80147A18, name descriptive: stores mBrightness and gives it to the models
    void Update();                                       // 0x80145334, per-frame part of every Execute, 118 calls
    void UpdateEquipModels(float squareDistance);  // 0x80148B38, name descriptive: squareDistance is not used
    // 0x80148B0C, name descriptive: one of mDamageSpheres, 0 out of range
    DamageSphere* GetDamageSphere(int index);
    bool IsShieldShown();                                // inlined in DrawRegister, the name is descriptive
    // this and the next three are inlined in Update, names descriptive
    void UpdateDamageInfos();
    void UpdateDissolve();
    void EndDissolve();
    float GetDissolveHeight();
    void DrawRegister();                                 // 0x80149A30, the common part of every Draw, 59 calls
    bool IsShownToCamera(float cameraSquareDistance);
    bool HasOverheadTexts() const;
    void DrawOverheadTexts();       // states like poison, and the mark of somebody who has noticed the player
    void DrawOverheadTextsAgain();  // not in the game: for the second player (CoopPlayers), whose camera is current
    // 0x8014C0B4, name descriptive: sets an entry of mBaseMotions and its speed
    void SetBaseMotion(int index, int motionNo);
    // 0x8014FD30, name descriptive: called after the common motions are set
    void UpdateCoat();
    // 0x8014C228, name descriptive: sets the common motions with SetBaseMotion
    void SetCommonMotions();
    void UpdateStatus();  // 0x8014C540, name descriptive
    void ChangeArms(int index, int swapOnly, int keepMotion);  // 0x8014DEE4, index in mArms
    void RemoveArms(int keepMotion);  // 0x8014EEC4, name descriptive
    void EquipArms(int kind, int id, int slot);          // 0x8014F2B4
    // Starts the reaction to a hit; info may be 0.
    // 0x8015076C, name descriptive
    void StartHitReaction(int hitId, const atn::Vector3& direction, const atn::Vector3& position, int time,
                          unsigned int flags, AttackInfo* info);
    // 0x80151448, name descriptive: the damage that every Damaged starts with
    void ApplyDamage(AttackInfo& info);
    // inlined in 0x801539E0: no weapon while it hides, name descriptive
    bool ChangesArmsInHide() const;
    // Is the hit with this id and skill to be ignored: already counted, invincible, or in a mode that takes no damage.
    bool IsIgnoreHit(int id, const db::Skill* skill) const;  // 0x801533C8, name descriptive
    void EndHide();  // 0x801539E0, name descriptive
    void CheckFloor();  // inlined in CharaTask::ControlActionSub
    // 0x80150460, name descriptive: stores the attacker of a combo
    void SetComboAttacker(CharaTask* attacker, int count);
    void StartHide(const GameScene::HideWall& edge, int keepMotion);  // 0x80153698, name descriptive: hides at an edge
    bool HasAiTarget() const;  // inlined in CharaTask::UpdateAITable, name descriptive
    bool SetHideSide(int side);  // 0x80153FD8, name descriptive: stores mHideSide and starts its motion
    void UpdateAiHideSide();  // 0x80154488, name descriptive
    // 0x801546F4, name descriptive: the arguments are not used
    void ResetStrategyAi(int strategyType, atn::Vector3 position, float length);
    void StartAttackFront(const db::Skill* skill);  // 0x801561E4, name descriptive
    // Attacks towards a point, with a jump if jumpKind is 1 or 2.
    // 0x801562A0, name descriptive
    void StartAttackTo(const db::Skill* skill, const atn::Vector3& target, int jumpKind, float radius, int forceJump,
                       int byButton, const CharaTask* chara);
    int FindHideSide();  // 0x80153B44, name descriptive: CharaPointMove::HIDE_SIDE_, where it is at the wall
    void StartHideSide();  // 0x80153FA0, name descriptive
    void StartGuardMountle(const atn::Vector3& direction);
    // 0x80155790, name descriptive: starts a ControlBase made by chr::ControlDive::ControlDive
    void StartDive(const atn::Vector3& direction);
    void EndHideSide();  // 0x80154344, name descriptive
    // Each attacks in the direction of a point; without a skill it takes db::SKILL_ID_MELEE.
    // 0x80157444, name descriptive: ControlAttackNext; the distance is not used
    void StartAttackNext(const db::Skill* skill, const atn::Vector3& target, float distance);
    // 0x8015783C, name descriptive: ControlMultiAttack; the distance is not used
    void StartMultiAttack(const db::Skill* skill, const atn::Vector3& target, float distance);
    // 0x80157C34, name descriptive: ControlSideWallAttack; the distance is not used
    void StartSideWallAttack(const db::Skill* skill, const atn::Vector3& target, float distance);
    // 0x80154654, name descriptive: stores mAiType and mAiNo and looks up mAITables
    void SetAITable(int aiType, int aiNo);
    // 0x8015495C, name descriptive: all four go to CharaAIData::ClearAction of mAIData
    void ClearAiAction(int clearGimmick, int endHide, int endGuard, int endChant);
    void SetCrouch(int enable);                          // stores mCrouch
    // 0x80158BB4, name descriptive: has the current motion reached its end
    bool IsAttackEnd();
    float GetControlHitEndFrame();
    int IsHitFrame();  // 0x80158CA4, name descriptive: slot 7 of mControl, 0 without one
    void StartDamageReaction(const atn::Vector3& direction, int motionNo);  // 0x8015E4B0, name descriptive
    // Bound with boost::bind by the chr controls, whose RTTI gives the signatures; the names are descriptive.
    void StartKnockdown(const atn::Vector3& direction, int motionNo, int hitGimmick);  // 0x8015E7A0, name descriptive
    int IsControlEnd() const;  // 0x8015EB2C, name descriptive
    void StartGetUp();  // 0x8015ECC4, name descriptive
    // 0x8015DEC0, name descriptive: starts a ControlBase made by chr::ControlGuardCounter::ControlGuardCounter
    void StartGuardCounter(const atn::Vector3& direction);
    void StartRevival(int time);  // 0x8015EFAC, name descriptive
    // 0x80161570, name descriptive: chr::ControlOneMotion (0x801C3DCC); order inferred
    void StartOneMotion(int motion, int loop, int time, float startFrame, float endFrame);
    // Explosion of a skill (none for an id up to 0) at the position of target, attacked by attacker.
    // 0x80164454, name descriptive
    void ExplodeSkill(int skillId, CharaTask* attacker, CharaTask* target, unsigned int flags);
    void EndAttractHate(int playEffect);  // 0x80164DCC, name descriptive
    void StartRestorePiyo();  // 0x801684A0, name descriptive
    void StartRestorePsycho();  // 0x80168B1C, name descriptive
    void StartCharge(const db::Skill* skill, int startsCharged, const atn::Vector3* position);  // 0x8016D74C
    void ClearChant();  // 0x8016DA4C, name descriptive
    // 0x8016E484, name in LastWorld_tools.rso, likely this one: is the kind of mCharaId (0x80219558) 0 to 6
    bool IsMainChara() const;
    // 0x8016E4C4, name descriptive: clears or sets CHARA_FLAG_HIDDEN
    void SetVisible(int visible);
    const db::MotionSpeed* GetMotionSpeed(int motionNo) const;  // inlined in CharaTask::SetBaseMotion, name descriptive
    void SetControlMode(int mode);                       // 0x8016E970
    void ResetControl(int keepHide, int keepGuard, int keepChant);  // 0x8016EB48, name descriptive
    // 0x8016F3D0, name descriptive: are both on the same side
    int IsSameSide(const CharaTask* other, int checkTeam) const;
    void MoveToWarpPoint(int id, int flags);  // 0x8017039C, name descriptive
    // 0x80170A20, name descriptive: moves to the target; a distance below 0 keeps the default
    void MoveToChara(CharaTask* target, float distance, int flags);
    void StartRestoreSleep();  // 0x80167C34, name descriptive: starts ControlCdnRestoreSleep
    // 0x80170F20, name descriptive: walks to a position
    void MoveToPosition(const atn::Vector3& target, int flags, float rotationY, float distance);
    void StopPointMove();  // 0x80171DB0, name descriptive
    // 0x801656A4, name descriptive: starts ControlLookAround, or its variant for the eggs
    void StartLookAround(int time);
    bool CanMovePath() const;  // 0x8017B3C0, name descriptive
    void StartPathMove();  // 0x8017B434, name descriptive: takes the nearest point of mPathPoints
    void ReleaseCannonball();  // 0x801750FC, name descriptive
    // 0x80176548, name descriptive: collision sphere of the character at a position
    atn::Sphere GetColliSphere(const atn::Vector3& position) const;
    void StartDragged(CharaTask* chara);
    void Deactivate();   // 0x801765D8, name descriptive
    void Activate();     // 0x80176ACC, name descriptive
    // 0x80176DFC, name descriptive: sets the bits of mMotionMoveFlags
    void SetMotionMoveFlags(int moves, int turns, int scales);
    // Each starts a chr control, given in the comment.
    // 0x80162A08, name descriptive: ControlLadder
    void StartLadder(const atn::Vector3& start, const atn::Vector3& end);
    // 0x80165F54, name descriptive: ControlClimbDeck
    void StartClimbDeck(const atn::Vector3& rotation);
    void StartSwapped();
    // 0x8016B8D4, name descriptive: ControlPushedDown
    void StartPushedDown(const atn::Vector3& direction, int endFallEarly, int heavy, int playVoice);
    // 0x80154EC4, name descriptive: ControlSwatTurn
    void StartSwatTurn(const atn::Vector3& goal, int hidePointNo);
    // 0x801551AC, name descriptive: ControlCoverSlip
    void StartCoverSlip();
    // 0x80155A88, name descriptive: ControlBackStep
    void StartBackStep(const atn::Vector3& goal, int adjustGoal);
    // 0x80158EF0, name descriptive: ControlAttackSetup
    void StartAttackSetup(int time);
    // 0x80159E9C, name descriptive: ControlChaseAssist
    void StartChaseAssist();
    // 0x8015A184, name descriptive: ControlChaseFollow
    void StartChaseFollow();
    // 0x80161B70, name descriptive: ControlOneMotionTransition
    void StartOneMotionTransition(int motion, const atn::Vector3& offset);
    // 0x80162720, name descriptive: ControlAlleyWay
    void StartAlleyWay(const atn::Vector3& start, const atn::Vector3& end);
    // 0x801638A0, name descriptive: ControlCrawling
    void StartCrawling(const atn::Vector3& start, const atn::Vector3& end);
    // 0x801681B0, name descriptive: ControlCdnPiyo
    void StartPiyo(const atn::Vector3& direction, int time, int isLong);
    // 0x8016D454, name descriptive: ControlTurnQuadruped
    void StartTurnQuadruped(float angle);
    // 0x8017518C, name descriptive: ControlCannonThrow
    void StartCannonThrow();
    // 0x8015AC48, name descriptive: ControlRelease
    void StartRelease(int motionNo);
    // 0x8015BAF0, name descriptive: ControlThrownAway
    void StartThrownAway(atn::Matrix3x4* matrix, int time);
    // 0x8015C6A0, name descriptive: ControlThreadRelease
    void StartThreadRelease();
    // 0x8015D5B0, name descriptive: ControlStickZanGurgCliff
    void StartStickZanGurgCliff(const atn::Vector3 position, const atn::Vector3 direction);
    // 0x8016624C, name descriptive: ControlCdnStone
    void StartStone(int noTimer);
    // 0x80166A54, name descriptive: ControlCdnRestoreParalyzed
    void StartRestoreParalyzed();
    // 0x8016794C, name descriptive: ControlCdnSleep
    void StartSleep();
    // 0x80168824, name descriptive: ControlCdnPsycho
    void StartPsycho(int isLong);
    // 0x80169F04, name descriptive: ControlGmkCoffinOpening
    void StartCoffinOpening(const atn::Vector3& position, float angle);
    // 0x8016A20C, name descriptive: ControlGmkCoffinOpen
    void StartCoffinOpen(const atn::Vector3& position, float angle, int hasEnemy);
    // 0x8016A814, name descriptive: ControlGmkTrapBat
    void StartTrapBat(float damage);
    // 0x8016CAD0, name descriptive: ControlAbsorbed
    void StartAbsorbed();
    // 0x8015802C, name descriptive: ControlSwapAttack
    void StartSwapAttack(const db::Skill* skill, CharaTask* target);
    // 0x801591E8, name descriptive: ControlWallUp at a wall
    void StartWallUp(const atn::Vector3& direction);
    // 0x8015A46C, name descriptive: ControlKnockdown
    void StartKnockdownDirection(const atn::Vector3& direction);
    // 0x8015F568, name descriptive: ControlChant
    void StartChantControl(const atn::Vector3& position, CharaTask* target, const db::Skill* skill);
    // 0x80160170, name descriptive: changes the skill of ControlChant
    void ChangeChantSkill(const db::Skill* skill, CharaTask* target);
    // 0x80164B00, name descriptive: starts to draw the hate
    void StartAttractHate(const AttractHateParam& param);
    // 0x80165284, name descriptive: reacts to a character that draws the hate
    void ReactToAttractHate(CharaTask* chara);
    // 0x80166544, name descriptive: ends COND_STONE
    void EndStone();
    void EndShade();                                               // 0x80167038, name descriptive: ends COND_SHADE
    // 0x80167640, name descriptive: ends COND_CHARM
    void EndCharm();
    void StartPoison();                                               // 0x80167F1C, name descriptive: colors the screen
    void EndPoison();                                                 // 0x80168048, name descriptive: undoes 0x80167F1C
    void EndCliffhang();  // 0x801696E0, name descriptive: ends CTRL_SUB_CLIFFHANG
    // 0x8016ADF4, name descriptive: can other change places with it
    bool CanSwap(const CharaTask* other) const;
    // 0x8016AFE8, name descriptive: changes places with the character in front of it
    bool SwapWithFrontChara(const atn::Vector3& direction);
    // 0x8016DAB0, name descriptive: frames that the chant still takes
    int GetRestChantTime() const;
    // 0x8016DC14, name descriptive: sets the target of the player
    void SetPlayerTarget(CharaTask* chara, int silent);
    void SetType(int type);                                         // 0x8016DF3C, name descriptive
    // 0x8016E5F0, name descriptive: shows or hides it, hiding stops the effects
    void SetBodyVisible(int visible);
    // 0x8016E864, name descriptive: speed of the motions
    float GetConditionMotionSpeed() const;
    // 0x8016F67C, name descriptive: is there a low wall in front of it
    bool HasLowWallInFront();
    // 0x8016F824, name descriptive: goes to a point of GameScene::mMovePointList
    void MoveToMovePoint(int id, int flags);
    // 0x8016FDCC, name descriptive: goes to a point of GameScene::mHidePointList
    void MoveToHidePoint(int id, int flags);
    // 0x80171420, name descriptive: goes to a character
    void MoveToCharaDistance(CharaTask* target, int flags, float distance);
    void StartPointMove();  // 0x801718F8, name descriptive: starts to move with mPointMove
    // 0x80171F3C, name descriptive: uses what is in front of it
    int UseFrontObject(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x801720AC, name descriptive: climbs over a low wall or over a guard
    bool ClimbOver(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x801725EC, name descriptive: climbs over a guard
    bool ClimbOverGuard(const atn::Vector3& position, const atn::Vector3& direction, CharaTask** result);
    // 0x80172EFC, name descriptive: runs up a wall after it pushed against it for some frames
    bool RunUpWall(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x8017380C, name descriptive: climbs a wall with the flag for it
    bool ClimbWall(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x80174104, name descriptive: sits down at an edge
    bool SitDownAtEdge(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x801749EC, name descriptive: jumps where the ground ends
    bool JumpAtEdge(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x8017547C, name descriptive: drags a character without HP
    void StartDragging(CharaTask* chara);
    // 0x80175A38, name descriptive: lets go of the character that it drags
    void ReleaseDragged();
    // 0x80176428, name descriptive: does the skill with this number act on it, or any skill
    bool IsInSkillEffect(int index) const;
    // 0x80175B18, name descriptive: chooses what the head looks at
    void UpdateLookTarget(float squareDistance);
    // 0x80176E30, name descriptive: is the character surrounded
    void UpdateSurrounded();
    // 0x801784BC, name descriptive: buffers the skill of the effect and the one that follows it
    int AddBufferedSkillOfEffect(const SkillEffect* effect, int isNotTarget);
    // 0x80178BFC, name descriptive: updates mBufferedSkills and their effects
    void UpdateBufferedSkills();
    // 0x80179AD0, name descriptive: sets or clears attributes of the model, the weapons and the equipment
    void SetModelAttributes(unsigned int attributes, int clear);
    bool CanSlash() const;                                          // 0x80179FA8, name descriptive: slash out of cover
    // 0x8017A33C, name descriptive: carries the character on its back; without one, release puts down
    // the one it has
    void SetCarriedChara(CharaTask* chara, int release);
    void StartSwim();                                               // 0x8017A504, name descriptive: starts to swim
    // 0x8017A5D8, name descriptive: starts or ends COND_HATE
    void SetAttractState(int enable);
    // 0x8017A9A8, name descriptive: does the enemy use the AI for the attract state
    bool UsesAttractAi() const;
    // 0x8017AD44, name descriptive: adds the files (CRC of the name) and the textures of the character
    void AddUsedFiles(atn::SimpleVector<unsigned int>& files,
                      atn::SimpleVector<atn::CompositeIntensityTintMulti::Result*>& textures);
    void SetPathPoints(const atn::SimpleVector<int>& points);       // 0x8017B1C4, name descriptive: sets mPathPoints
    // 0x8017C7F8, name descriptive: changes the materials of the character and stores mTransparent
    void SetTransparent(int transparent);
    // 0x8017C9AC, name descriptive: point on the view ray of the camera nearest to the character
    atn::Vector3 GetNearestViewRayPoint() const;
    // 0x801588A0, name descriptive: ControlHighJumpAttack
    void StartHighJumpAttack(const db::Skill* skill, const atn::Vector3& position);
    void StartWallUp(const atn::Vector3& position, const atn::Vector3& direction);
    // 0x801595BC, name descriptive: ControlCaught
    void StartCaught(atn::Matrix3x4* node, int releaseSwingCount, int motionNo, int releaseMotionNo);
    // 0x801598B4, name descriptive: ControlChaseCaught
    void StartChaseCaught(CharaTask* chaser, int releaseSwingCount, int time);
    // 0x80159BA4, name descriptive: ControlChaseCatch
    void StartChaseCatch(CharaTask* caughtChara);
    // 0x8015AF40, name descriptive: ControlMatHold
    void StartMatHold(atn::Matrix3x4* node);
    // 0x8015B238, name descriptive: ControlMatHoldRelease
    void StartMatHoldRelease();
    // 0x8015B520, name descriptive: ControlMatHoldDamage
    void StartMatHoldDamage();
    // 0x8015B808, name descriptive: ControlThrown
    void StartThrown(const atn::Vector3& target, int time);
    // 0x8015BDD8, name descriptive: ControlThrownAvoid
    void StartThrownAvoid(atn::Matrix3x4* node, const atn::Vector3& velocity);
    // 0x8015C0C0, name descriptive: ControlThreadCatch
    void StartThreadCatch(CharaTask* enemy, int playSound);
    void StartThreadDead(CharaTask* enemy);  // 0x8015C3A8, name descriptive: ControlThreadDead
    void StartAbsorbedHP(CharaTask* enemy, const db::Skill* skill);  // 0x8015C988, name descriptive: ControlAbsorbedHP
    // 0x8015CC70, name descriptive: ControlCliffhangZanGurg
    void StartCliffhangZanGurg(const atn::Vector3 start, const atn::Vector3 end, const atn::Vector3 endDirection);
    // 0x8015CF98, name descriptive: ControlEndCliffhangZanGurg
    void StartEndCliffhangZanGurg(const atn::Vector3 center);
    // 0x8015D2A0, name descriptive: ControlStickZanGurgStand
    void StartStickZanGurgStand(const atn::Vector3 position, const atn::Vector3 direction);
    // 0x8015D8C0, name descriptive: ControlGuard
    void StartControlGuard(const atn::Vector3& direction, CharaTask* attacker, float speed);
    // 0x8015E1B8, name descriptive: ControlAvoid
    void StartAvoid(const atn::Vector3& direction);
    void StartMagic(int atPosition, float explodeScale);                          // ControlMagic with mSkill
    void StartUseSkill(const SkillPack* pack, CharaTask* target, int motionNo, const char* node,
                       float frame);  // 0x8016125C, name descriptive: ControlUseSkill
    // 0x80161880, name descriptive: ControlOneMotionTarget
    void StartOneMotionTarget(int motionNo, const atn::Matrix3x4* target, int loop);
    // 0x80161E58, name descriptive: ControlDuckUnderA
    void StartDuckUnderA();
    // 0x80162140, name descriptive: ControlDuckUnderB
    void StartDuckUnderB(const atn::Vector3& start, const atn::Vector3& end);
    // 0x80162428, name descriptive: ControlDuckJoist
    void StartDuckJoist(const atn::Vector3& rotation);
    // 0x80162CF0, name descriptive: ControlConstrict
    void StartConstrict(const atn::Vector3& start, const atn::Vector3& end, float speed);
    // 0x80162FE8, name descriptive: ControlBumpHead
    void StartBumpHead(const atn::Vector3& start, const atn::Vector3& end);
    // 0x801632D0, name descriptive: ControlStepOn
    void StartStepOn(const atn::Vector3& start, const atn::Vector3& end);
    // 0x801635B8, name descriptive: ControlThroughRope
    void StartThroughRope(const atn::Vector3& start, const atn::Vector3& end);
    // 0x80163B88, name descriptive: ControlDiveIntoWater
    void StartDiveIntoWater(const atn::Vector3& start, const atn::Vector3& end);
    // 0x80163E70, name descriptive: ControlRideBeast
    void StartRideBeast(CharaTask* beast);
    void StartBoundShade(int time, int skillId);  // 0x80164168, name descriptive: ControlBoundShade
    void StartJumpAt(const atn::Vector3 position, CharaTask* target);  // 0x801644D4, name descriptive: ControlJumpAt
    // 0x801647BC, name descriptive: ControlAttractHateCharge
    void StartAttractHateCharge();
    // 0x80164F54, name descriptive: ControlDetect
    void StartDetect(int time);
    // 0x80165C5C, name descriptive: ControlShoot
    void StartShoot(int skillId, const atn::Vector3& position, const atn::Vector3& direction);
    // 0x8016676C, name descriptive: ControlCdnParalyzed
    void StartParalyzed();
    // 0x80166D3C, name descriptive: ControlCdnBetray
    void StartShade(int team);
    // 0x80167344, name descriptive: the same, for COND_CHARM
    void StartCharm(int team);
    // 0x8016939C, name descriptive: ControlCliffhang
    void StartCliffhang(int pointId, float angle, int flags);
    // 0x801698E4, name descriptive: ControlFallDead
    void StartFallDead(const atn::Vector3& rotation);
    // 0x8016A504, name descriptive: ControlGmkCoffinGetUp
    void StartCoffinGetUp(const atn::Vector3& position, const atn::Vector3& rotation);
    // 0x8016AB0C, name descriptive: ControlGmkBreakArmor
    void StartBreakArmor(GimmickCommon* gimmick, Np131LivingArmor* armor);
    // Starts ControlPushedAvoid after several pushes. Inlined in CharaTask::MoveWithTurn, where the direction is a
    // temporary that is calculated before the tests; the name is descriptive.
    void AddPush(const atn::Vector3& direction, CharaTask* other);
    // 0x8016BBCC, name descriptive: ControlOttotto
    void StartOttotto(const atn::Vector3& direction, int time, int motionNo);
    void StartStool();
    // 0x8016BEDC, name descriptive: ControlThrust
    void StartThrustControl(CharaTask* enemy, atn::Vector3 offset);
    // ControlThrust without repeats, removed by the linker
    void StartSingleThrust(CharaTask* enemy, atn::Vector3 offset);
    void StartThrustForCrab(CharaTask* enemy);  // 0x8016C1E0, name descriptive: ControlThrustForCrab
    // 0x8016C4D8, name descriptive: ControlThrustForKraken
    void StartThrustForKraken(Em302Kraken* kraken, const atn::Vector3 position);
    // 0x8016C7D8, name descriptive: ControlStickByQuark
    void StartStickByQuark(CharaTask* enemy);
    // 0x8016CDB8, name descriptive: ControlStagger
    void StartStaggerControl(int time, int kind);
    // 0x8016D0A0, name descriptive: ControlSlip
    void StartSlip(int inPlace);
    // 0x80174E04, name descriptive: ControlCannonLift
    void StartCannonLift(gmk::Cannonball* ball);
    void SetProgramControl(chr::ControlBase* control);   // 0x80178208
    const db::Skill* FindBufferedSkill(int id) const;  // inlined in CharaTask::GetMagicGuardType
    const db::Skill* FindBufferedSkill(int id, unsigned int flags) const;  // inlined in 0x801789D8, name descriptive
    // 0x801789D8, name descriptive: is there an entry of mBufferedSkills
    bool HasBufferedSkill(int id, unsigned int flags) const;
    // Adds an entry to mBufferedSkills, or changes the one with the same skill whose user is on the side of chara.
    // 0x80178668, name descriptive
    bool AddBufferedSkill(const db::Skill* skill, const db::SkillBase* sourceSkill, int count, CharaTask* chara,
                          int isNotTarget);
    // 0x80178864, name descriptive: removes an entry of mBufferedSkills
    bool RemoveBufferedSkill(const db::Skill* skill, const CharaTask* chara);
    void ClearBufferedSkills();  // 0x80178A6C, name descriptive
    // 0x80179A34, name descriptive: number read from the id name of mIdTable
    int GetIdNameNumber() const;
    // 0x80179AB4, name descriptive: kind of the id name of mIdTable (0x80208748)
    int GetIdNameType() const;
    unsigned int GetColliMask() const;                   // 0x80179D44, name descriptive: collision mask for mType
    // Is there a wall between two points? Always inlined; inferred from 14 places with this call, name descriptive.
    int IsWall(const atn::Vector3& start, const atn::Vector3& end) const {
        return atn::ColliList::GetInstance()->FindSegmentHit(0, start, end,
                                                             GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0);
    }
    // 0x80288E30, name descriptive, its callers do not inline it
    void SetTurnRate(float turnRate) { mTurnRate = turnRate; }
    // 0x8017A300, name descriptive: stores mParam and initialises mStatus again
    void SetParam(CharaParam* param);
    // 0x8017AC2C, name descriptive: plays the effect 0x80106680 of BattleTask
    void PlayTensionMaxEfp();
    void SetSeatChara(CharaTask* chara);                 // 0x8017AC3C, name descriptive: stores mSeatChara
    bool IsControlLocked() const;  // 0x8017C974, name descriptive

    // 0x8014C468, name descriptive: sets the motion 0 for the weapon
    void SetWeaponWaitMotion();
    // 0x8014EE48, name descriptive: takes the second weapon of a character with two
    void SetSecondArms();
    // 0x8014EF48, name descriptive: puts the weapons at the nodes of the hands
    void AttachArms();
    void RemoveArmsById(int kind, int id);               // 0x8014F4FC, name descriptive: removes a weapon from mArms
    void ReplaceArms(int index, int kind, int id);       // 0x8014F5D4, name descriptive: replaces the weapon at index
    // 0x8014F698, name descriptive: creates mTempArms, and mTempSubArms for the other hand
    void EquipSpecialArms(int kind, int id, int notify);
    // 0x8014F960, name descriptive: drops mTempArms and mTempSubArms
    void RemoveSpecialArms(int notify);
    bool IsArmsShown();  // 0x8014FB60, name descriptive
    void EquipProtector(int kind, int number, int hide);  // creates an element of mProtectorParts
    void SetProtector(int kind, Protector* protector);   // replaces an element of mProtectorParts
    int IsLoadingArms();                                 // 0x8014FAD0
    int IsLoadingParts();                                // inlined in CharaTask::IsLoading, name descriptive
    void CreatePartsMatrixMap();                         // inlined in CharaTask::IsLoading, name descriptive
    void DisablePartsShadow();                           // inlined in CharaTask::IsLoading, name descriptive
    void EnablePartsShadow();                            // inlined in CharaTask::Update, name descriptive
    const char* GetCharaIdName() const;                  // 0x8017C904, "ch%04d_%02d" in a static buffer
    // Is mMainArms a weapon of ArmsParam::CATEGORY_SWORD, CROSSBOW or MAGIC.
    bool HasSwordArms() const;  // 0x8014FCC4, name descriptive
    bool HasCrossbow() const;  // 0x8014FCE8, name descriptive
    bool HasMagicArms() const;  // 0x8014FD0C, name descriptive: ArmsParam::CATEGORY_MAGIC
    int GetAiKind() const;  // 0x8015487C, name descriptive: StrategyAi::AI_KIND_
    void UpdateAITable();  // 0x80154C08, name descriptive
    // 0x8015061C, name descriptive: would an attack of that character continue the combo
    int IsComboFromTeam(const CharaTask* chara) const;
    bool CanHitFriend(const CharaTask* other) const;  // 0x80154E38, name descriptive
    // 0x80155D70, name descriptive: is it in the first 30 frames of CTRL_SUB_DIVE
    bool IsEarlyDive() const;
    // 0x80156120, name descriptive: is other within 45 degrees of the direction it looks in
    bool IsInFront(const CharaTask* other) const;
    // 0x80158E1C, name descriptive: GetDirection of mControl, (0, 0, 1) without one
    atn::Vector3 GetControlDirection();
    // 0x8016034C, name descriptive: as ClearChant, then StartDropDown
    void ResetToDropDown();
    // 0x80164D24, name descriptive: counts the timers of mAttractHateParam down
    void UpdateAttractHate();
    // 0x80164EF4, name descriptive: time that has passed since the hate is drawn
    int GetAttractHateTime() const;
    void StartStoneTimer();                              // 0x80166760, name descriptive: starts the timer mStoneTime
    // Each forwards to the effect function of BattleTask, mostly with mModel as key and as model.
    void StartWeakPoison();  // 0x80168170, name descriptive
    void EndWeakPoison();    // 0x80168190, name descriptive
    void StartBetobeto();  // 0x80168788, name descriptive
    void EndBetobeto();  // 0x801687D8, name descriptive
    void StartSilence();  // 0x80168E04, name descriptive
    void EndSilence();   // 0x80168E60, name descriptive
    void StartConfusion();  // 0x80168E80, name descriptive
    void EndConfusion();  // 0x80168EA0, name descriptive
    void StartGuardBreak();  // 0x80168EC0, name descriptive
    void EndGuardBreak();  // 0x80168F3C, name descriptive
    // Both calculate the parameters of mStatus again.
    void StartLevelDown();  // 0x80168F5C, name descriptive
    void EndLevelDown();  // 0x80168F94, name descriptive
    bool IsCoffinGetUpEnd() const;  // 0x8016A7EC, name descriptive: not CTRL_SUB_COFFIN_GET_UP
    // 0x8016D3F8, name descriptive: CTRL_SUB_SLIP, or CTRL_SUB_ONE_MOTION with CH_PMN_10_03
    bool IsSlipping() const;
    bool CanAct() const;                                 // 0x8016DCD4, name descriptive
    // 0x8016DDB0, name descriptive: is it in its normal mode; ignoreCanAct leaves out CanAct
    bool IsNormalMode(int ignoreCanAct) const;
    // 0x8016E71C, name descriptive: starts or stops the effects of the equipment
    void SetArmsEffects(int visible, int stop);
    void StopProtectorEffects(int stop);  // 0x8016E800, name descriptive: stops the effects of mProtectorParts
    bool IsSameSideType(int type) const;  // 0x8016F368, name descriptive: is that type on the same side
    // mAttackers: the characters that attack this one.
    bool HasAttacker(const CharaTask* chara) const;  // 0x8016F4D8, name descriptive: is it in the list
    int GetAttackedMax() const {  // inlined, name descriptive
        int max = mAttackedMax;
        if (mProvoking) {
            max *= 2;
        }
        return max;
    }
    // 0x8016F530, name descriptive: puts it in the list, false if there is no room
    bool AddAttacker(CharaTask* chara);
    bool RemoveAttacker(const CharaTask* chara);        // 0x8016F5EC, name descriptive: takes it out of the list
    void ClearAttackers();                              // 0x8016F634, name descriptive: clears the list
    bool IsCaughtByThread() const;                      // 0x80175AEC, name descriptive: CTRL_SUB_THREAD_
    // 0x8017639C, name descriptive: puts it in mAppliedEffects, false if there is no room
    bool AddSkillEffect(SkillEffect* effect);
    bool RemoveSkillEffect(const SkillEffect* effect);  // 0x801763E0, name descriptive: takes it out of mAppliedEffects
    // 0x80178018, name descriptive: rotation of the stick, mRotation if it is hardly moved
    atn::Vector3 GetStickRotation();
    float GetStickLength();                             // 0x80178078, name descriptive: how far the stick is moved
    // 0x80178088, name descriptive: slot 3 of mControl, mPosition without one
    atn::Vector3 GetControlPosition() const;
    atn::Vector3 GetOverheadPosition() const;  // 0x80178164, name descriptive
    atn::Vector3 GetCapsuleCenter() const;  // 0x801781B0, name descriptive: centre of mColliCapsule
    unsigned int GetSkillBuffFlags(const db::Skill* skill, int isNotTarget);  // 0x80179730, name descriptive
    // 0x801799BC, name descriptive: GetSkillBuffFlags for every entry of mBufferedSkills
    int GetBufferedSkillFlags();
    bool CanPlayVoice(int voice) const;                 // 0x80179EBC, name descriptive: may it say that now
    // 0x80179F98, name descriptive: stores mLastVoice and starts the timer mVoiceWait
    void SetLastVoice(int voice);
    // 0x8017A160, name descriptive: that of mControl in CONTROL_MODE_PROGRAM, 0 without one
    int GetHitEffectNo();
    // 0x8017A228, name descriptive: that of mControl in CONTROL_MODE_PROGRAM, -1 without one
    int GetDamageMotionNo(int isKnockdown);
    // 0x8017A450, name descriptive: slot 10 of mControl, 0 without one
    int GetHitIndex();
    void SetAiTargetTable(int number);                  // 0x8017ABD4, name descriptive: looks up mAITables[1]
    int GetAiTargetTableNo() const;                     // 0x8017AC08, name descriptive: number of mAITables[1]
    float GetSkillScale() const;  // 0x8017AC24, name descriptive
    void LeaveSeat(int clear);  // 0x8017AC44, name descriptive: stops moving; clear also clears mSeatChara
    // 0x8017B16C, a second function with the code of ChangesArmsInHide,
    // called when a chanting character is hit; own name unknown
    bool ChangesArmsInHideSecond() const;
    void ClearPathIndex();                              // 0x8017BC4C, name descriptive: no entry of mPathPoints
    bool GetControlLock() const;                        // 0x8017C9A0, name descriptive: CHARA_FLAG_CONTROL_LOCK
    // 0x8017CB2C, name descriptive: FLAG_SUMMONED of mPointFlags, or one of three characters that are summoned
    bool IsSummoned() const;

    // Weak functions in the game: small functions inline them, large ones call them. The names are in
    // LastWorld_tools.rso, which has inline copies of most of them that return the same members.
    atn::Model* GetModel() { return &mModel; }                      // 0x8000DD0C
    const atn::Model* GetModel() const { return &mModel; }          // 0x800F84C8
    CharaStatus* GetStatus() { return &mStatus; }                   // 0x800F52F0
    CharaAIData* GetAIData() { return &mAIData; }                   // 0x800F530C
    // inlined in GameCamera::UpdateChant and StartChant
    const atn::Vector3& GetSkillTargetPosition() const { return mProgramAction.mTarget; }
    // 0x803D6FDC, weak; also inlined in GameCamera::UpdateChant
    const ProgramAction& GetProgramAction() const { return mProgramAction; }
    float GetInertia() const { return mInertia; }  // inlined in GameScene::FindHideWall; the name is descriptive
    void SetInertia(float inertia) { mInertia = inertia; }  // inlined in 0x801A90E4; the name is descriptive
    void SetMoveSpeed(float speed) { mMoveSpeed = speed; }  // inlined, name in LastWorld_tools.rso
    float GetMoveSpeed() const { return mMoveSpeed; }  // inlined in 0x8039F9A4; the name is descriptive
    // inlined in PlayerManager::SetLeader and GimmickManager::HasReinforcePoint; name in LastWorld_tools.rso
    int GetScriptId() const { return mScriptID; }
    void SetScriptId(int no) { mScriptID = no; }  // 0x8000DCFC, name descriptive
    int GetCharaId() const { return mCharaId; }                     // 0x8000D9F8
    const atn::Vector3& GetColliOffset() const { return mColliOffset; }
    const atn::Vector3& GetPosition() const { return mPosition; }   // 0x8013C38C
    const atn::Vector3& GetScale() const { return mScale; }         // 0x803727D4, name descriptive
    const atn::Vector3& GetRotation() const { return mRotation; }  // 0x8012A1B8, name descriptive
    // Both are inlined; the names are in LastWorld_tools.rso, the reference types are inferred.
    CharaFaceControl& GetFaceControl() { return mFaceControl; }
    atn::LipSyncControl& GetLipControl() { return mLipSyncControl; }
    CharaSightControl& GetSightControl() { return mSightControl; }  // 0x80373094, name descriptive
    bool IsPlayer() const { return mType == TYPE_PLAYER; }                    // 0x800F7F80

    // Weak functions in the game, the names are descriptive if nothing else is said.
    // 0x8014052C, name in LastWorld_tools.rso: direction that the character looks in
    atn::Vector3 GetDirection() const {
        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::RotMatrixY(mRotation.y));
        return direction;
    }
    int GetType() const { return mType; }
    bool IsNpc() const { return mType == TYPE_NPC || mType == 4; }    // 0x800F7F60, name descriptive
    int GetAttractHate() const { return mAttractHate; }           // 0x800F5300
    unsigned int IsBoss() const { return mBoss; }           // 0x803D70A8, name in LastWorld_tools.rso
    int IsInactive() const { return mInactive; }                // inlined at 0x80246DA4 and 0x802474D8
    int GetActionMode() const { return mActionMode; }           // 0x80382A00
    int GetHideSide() const { return mHideSide; }                   // 0x8038B648
    // The version for a const character, which GameCamera uses, and the other one.
    chr::ControlBase* GetControl() const { return mControl.get(); }  // 0x80387540
    chr::ControlBase* GetControl() { return mControl.get(); }        // 0x80318F90
    int GetCtrlMode() const { return mCtrlMode; }               // 0x80267B20
    int GetCtrlModeSub() const { return mCtrlModeSub; }                   // 0x80267B28
    int GetStoneTime() const { return mStoneTime; }                   // 0x805ABD70
    // The part of the timer mStoneTime that is over. Inlined in chr::ControlAttackBase::GetMotionSpeed (order of the
    // constants), descriptive name.
    float GetStoneTimeRate() const { return 1.0f - (float)mStoneTime / (float)mStoneTimeMax; }
    bool IsEnemy() const { return mType == TYPE_ENEMY; }                  // 0x8013A158, name descriptive
    CharaTask* GetLookTarget() const { return mLookTarget; }            // 0x8013C478
    int GetHide() const { return mHide; }           // 0x8013C3A8
    // Inlined in BattleTask::Throw (0x800F8574), descriptive name.
    void AddSpreadReduction(float value) {
        float next = mSpreadReduction + value;
        if (next > 1.0f) {
            next = 1.0f;
        }
        mSpreadReduction = next;
    }
    // inlined in BattleTask::UpdateHate, descriptive
    unsigned int GetAttractHateStartTime() const { return mAttractHateParam.mStartTime; }
    unsigned int GetProvokeStartTime() const { return mProvokeStartTime; }  // inlined in BattleTask::UpdateHate
    int IsRevivable() const { return mIsRevivable; }                        // descriptive
    int GetCrouch() const { return mCrouch; }           // 0x801479D8
    bool IsChanting() const;                                        // 0x80160324, name descriptive

    int GetBaseMotions(int index) const { return mBaseMotions[index]; }          // 0x801370B8
    int GetAttractHateCharging() const { return mAttractHateCharging; }  // 0x80139E90, name descriptive
    bool HasCannonball() const { return mCannonball != 0; }                  // 0x80139E9C
    gmk::Cannonball* GetCannonball() const { return mCannonball; }           // inlined in 0x801A10CC
    int GetCarried() const { return mCarried; }
    int GetInWater() const { return mInWater; }                  // 0x80139EB0
    int GetModelEfpPlaying() const { return mModelEfpPlaying; }                  // inlined in Event::Actor::SaveState
    bool HasSeatChara() const { return mSeatChara != 0; }                  // inlined in Event::Actor::RestoreState
    bool HasDragger() const { return mDragger != 0; }                    // inlined in CharaTask::Update
    int GetArms() const { return mArmsNo; }                            // inlined in 0x801CF3C0, name descriptive
    bool HasArms() const { return mArmsNo >= 0; }                      // inlined in DrawRegister, name descriptive
    bool HasDragTarget() const { return mDragTarget != 0; }                    // 0x80139EBC
    int GetGuard() const { return mGuard; }                  // 0x80139ED0
    int GetGuardStance() const { return mGuardStance; }                // 0x80139EDC
    // 0x80139EE8, name descriptive: CHARA_FLAG_DOUBLE_SPEED
    int HasDoubleSpeed() const { return (mCharaFlags & CHARA_FLAG_DOUBLE_SPEED) != 0; }
    bool HasPath() const { return mPathPoints.size() >= 2; }  // 0x80139F04, name descriptive
    int GetAiNo() const { return mAiNo; }                          // 0x80139EFC
    int GetPrevCtrlMode() const { return mPrevCtrlMode; }              // 0x8013A150
    bool CheckFlag(unsigned int mask) const { return (mCharaFlags & mask) == mask; }  // 0x8013C404, name descriptive
    void ClearFlag(int flags) { mCharaFlags &= ~flags; }  // inlined in 0x803F9624, name in LastWorld_tools.rso
    float GetCollisionRadius() const { return mCollisionRadius; }  // 0x8013C42C
    float GetCollisionHeight() const { return mCollisionHeight; }  // inlined in 0x8017C4C4, name descriptive
    bool IsShootWaitEnd() const { return mShootWait <= 0; }  // 0x8013C444, name descriptive
    Arms* GetMainArms() const { return mMainArms; }                        // 0x8013C458
    // A second weak function with the code of GetMainArms: GameUI::UpdateScreen calls both. Its own name is unknown.
    Arms* GetMainArmsSecond() const { return mMainArms; }                  // 0x803D71D4
    void SetGuard(int guard) { mGuard = guard; }             // 0x8013C460
    void SetGuardStance(int guardStance) { mGuardStance = guardStance; }  // 0x801C1050
    void SetLookTarget(CharaTask* target) { mLookTarget = target; }            // 0x8013C470
    // inlined in CharaTask::ApplyDamage and ChaseManager::Execute, name descriptive
    bool IsHidingAtSide() const { return GetHide() && mHideSide != CharaPointMove::HIDE_SIDE_NONE; }
    bool IsFriend() const { return mType == TYPE_FRIEND; }                         // 0x80140518, name descriptive
    bool IsPlayerOrBoss() const {  // name descriptive: TYPE_PLAYER or mBoss 1
        bool result = true;
        if (mType != TYPE_PLAYER && mBoss != 1) {
            result = false;
        }
        return result;
    }      // inlined in CharaTask::DrawRegister
    // Inlined in CharaTask::Update, which compares the two ids one by one; the names are descriptive.
    bool IsZangurg() const { return mCharaId == db::CHARA_ID_MP_ZANGURG; }
    bool IsBerith() const { return mCharaId == db::CHARA_ID_MP_BERITH; }
    // Inlined in CharaTask::DrawRegister, the name is descriptive.
    bool IsPartVisible(int kind) const {
        return (mVisibleParts & (1u << kind)) == (1u << kind);
    }
    int GetRemote() const { return mRemote; }                  // 0x80148334
    int GetHideLow() const { return mHideLow; }                  // 0x8014969C
    int IsSwallowed() const { return mSwallowed; }                     // inlined in BattleTask::FindLockOnPoint
    const atn::Vector3& GetVelocity() const { return mVelocity; }
    void SetVelocity(const atn::Vector3& velocity) { mVelocity = velocity; }  // inlined in chr/ControlDamage.cpp
    // 0x80198514, name descriptive
    void SetPushVelocity(const atn::Vector3& pushVelocity) { mPushVelocity = pushVelocity; }
    atn::static_vector<Arms*, 8>& GetArmsList() { return mArms; }  // 0x80266FA4, name descriptive

    // Inlined in CharaTask::MoveWithTurn (0x80140588 has it written out), the name is descriptive:
    // how much of the angle it turns by in one frame.
    float GetTurn(float angle) const {
        float rate = mTurnRate;
        if (mInWater && CheckFlag(CHARA_FLAG_SWIM)) {
            rate *= 0.1f;
        }
        float scale = atn::Abs(angle / (float)M_PI);
        scale *= 0.75f;
        rate *= 1.0f + scale;
        angle *= rate;
        return angle;
    }

    // Inlined in CharaTask::StartAttackNext and its two neighbours, the name is descriptive.
    void SetSkill(const db::Skill* skill) {
        mPrevSkill = mSkill;
        mSkill = skill;
    }

    // Inlined setters, names descriptive. The constructors at 0x801B409C and 0x801B4238 and
    // 0x8019A524 load the owner after the argument, as a call to an inline function does.
    void SetPosition(const atn::Vector3& position) { mPosition = position; }
    void SetRotation(const atn::Vector3& rotation) { mRotation = rotation; }
    void SetCtrlModeSub(int ctrlModeSub) { mCtrlModeSub = ctrlModeSub; }
    void ClearTwist() {  // inlined in chr/ControlPushed.cpp, name descriptive
        mTurnTwist = 0.0f;
        mLeanTwist = 0.0f;
    }
    void ClearUpperRandomMotion() {  // inlined in chr/ControlPushed.cpp, name descriptive
        mModel.ClearMotion(3, 0.0f);
        mUpperRandomMotion = -1;
    }
    void StoreActionMode(int mode) { mActionMode = mode; }  // 0x802657FC, name descriptive
    int GetDeadDone() const { return mDeadDone; }  // 0x804E6510, name descriptive
    void SetDeadDone(int deadDone) { mDeadDone = deadDone; }                 // 0x804D5F5C
    void SetControlLock(int enable) {  // 0x804D63AC, name descriptive
        if (enable) {
            mCharaFlags |= CHARA_FLAG_CONTROL_LOCK;
        } else {
            mCharaFlags &= ~CHARA_FLAG_CONTROL_LOCK;
        }
    }
    const CharaParam* GetParam() const { return mParam; }                        // 0x804D63DC
    const db::AITable* GetAITable() const { return mAITable; }             // inlined in 0x8001794C and 0x80014A5C
    // Counter for work that is not done in every frame, inlined in CharaTask::MoveWithTurn and Update.
    // The name is descriptive.
    int GetUpdateCount() const { return mUpdateCount + mUnique; }
    int GetUnique() const { return mUnique; }                            // inlined in AIManager::RunTownScript
    // 0x804D63EC, name in LastWorld_tools.rso
    Protector* GetProtector(int index) { return mProtectorParts[index]; }
    void SetIdTable(const db::CharaIdTable* table) { mIdTable = table; }           // 0x804D6488
    // 0x803D7100, name in LastWorld_tools.rso
    const db::CharaIdTable* GetCharaIdTable() const { return mIdTable; }
    void SetTeam(int team) {                                                   // 0x804D6490
        mPrevTeam = mTeam;
        mTeam = team;
    }
    atn::ColliCapsule* GetColliCapsule() { return &mColliCapsule; }              // 0x80198C00
    const atn::Vector3& GetPrevPositions(int index) const { return mPrevPositions[index]; }  // 0x804E8094
    int GetHideFrame() const { return mHideFrame; }                                    // 0x804E80A4
    float GetPrevRotationsY(int index) const { return mPrevRotationsY[index]; }                // 0x804E80AC
    int GetReferenceNodeNo() const { return mReferenceNodeNo; }                                    // 0x804E80BC
    float GetWallPushBack() const { return mWallPushBack; }                                  // 0x804E80C4
    // Inlined in MP::ApplyMoveData and OnEnemyUpdateLoc, the names are descriptive.
    void SetNetMove(const atn::Vector3& move) { mNetMove = move; }
    void SetNetReferenceTranslation(const atn::Vector3& translation) { mNetReferenceTranslation = translation; }
    void SetAimDirection(const atn::Vector3& direction) { mAimDirection = direction; }
    const atn::Vector3& GetAimDirection() const { return mAimDirection; }                    // 0x804E81C8
    void SetFlag(int flags) { mCharaFlags |= flags; }  // 0x803396EC, name in LastWorld_tools.rso
    void SetUntargetable(int enable) {                               // 0x80339F34, name descriptive, see IsUntargetable
        if (enable) {
            mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
        } else {
            mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        }
    }
    void SetTwist(float turnTwist, float leanTwist) {  // 0x8018B87C loads the owner once
        mTurnTwist = turnTwist;
        mLeanTwist = leanTwist;
    }
    void SetAttachMatrix(atn::Matrix3x4* matrix) { mAttachMatrix = matrix; }  // the destructor at 0x801993EC
    atn::Matrix3x4* GetAttachMatrix() const { return mAttachMatrix; }

    // Inlined in BattleTask::CalcBattlePosition (register use) and used in Em315Coffin, the name is descriptive.
    atn::static_vector<SurroundChara, 8>& GetSurroundCharas() { return mSurroundCharas; }
    // Point of the body that a hit of damage sphere `no` starts from: the middle of the capsule for the first sphere of
    // a body, else the sphere. Inlined in BattleTask::ApplyAttackHit, ApplyExplodeHit, ApplySkillHit and MP::OnHit,
    // the name is descriptive.
    atn::Vector3 GetDamagePosition(int no) {
        atn::Vector3 position;
        if (no == 0 && mHasBodyDamageSphere) {
            atn::Vector3 start = mColliCapsule.GetStart();
            atn::Vector3 end = mColliCapsule.GetEnd();
            float height = 0.5f * (end.y - start.y);
            position = mColliCapsule.GetStart();
            position.y += height;
        } else {
            position = GetDamageSphere(no)->mPosition;
        }
        return position;
    }
    const atn::SimpleVector<DamageSphere>& GetDamageSpheres() const { return mDamageSpheres; }  // 0x803D6EB8
    bool HasMainArms() const { return mMainArms != 0; }                                          // 0x803D7028
    float GetChantFrame() const { return mChantFrame; }       // 0x803D707C
    void SetChantFrame(float frame) { mChantFrame = frame; }  // inlined in MP::ApplyCharaPacket
    void SetChantTime(float time) { mChantTime = time; }  // inlined in MP::ApplyCharaPacket
    float GetChantTime() const { return mChantTime; }     // 0x803D7074
    int GetShowStatus() const { return mShowStatus; }                                        // 0x803D6EAC
    // 0x803D719C, name descriptive: SKILL_EFFECT_OWN_AURA
    int HasOwnAura() const { return (mSkillEffectFlags & SKILL_EFFECT_OWN_AURA) != 0; }

    // Inlined checks, names descriptive. The same code is at 0x801AE6D4 and 0x80441F50.
    // inlined at 0x80251A30, see SetVisible
    int IsVisible() const {
        return !((mCharaFlags & CHARA_FLAG_HIDDEN) == CHARA_FLAG_HIDDEN);
    }
    // The change of mPushVelocity in one frame.
    // Inlined in the functions that move a character, the name is descriptive.
    static atn::Vector3 GetBrake(const atn::Vector3& push, float step) {
        return atn::Vector3(push.x * MIN(1.0f, (1.0f - 0.8f) * step), push.y * MIN(1.0f, (1.0f - 0.8f) * step),
                            push.z * MIN(1.0f, (1.0f - 0.8f) * step));
    }
    bool IsRunning() const { return !IsFreezeTask() && !IsPausedTask(); }  // name descriptive
    bool IsDead() const {  // name descriptive: COND_DEAD
        return mStatus.CheckCondition(CharaStatus::COND_DEAD);
    }
    // Inlined in BattleCharaTask::ExecActionMode and BattleTask::UpdateEnemyNotice, name descriptive.
    bool IsAttackAction() const {
        return mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub >= CTRL_SUB_ATTACK &&
               mCtrlModeSub < CTRL_SUB_ATTACK_SETUP;
    }
    bool IsRunningAlive() const { return IsRunning() && !IsDead(); }  // name descriptive: runs and is not dead
    // inlined in PlayersFrameBuffer::Save, name descriptive
    int IsFrozenOrPaused() const { return IsFreezeTask() || IsPausedTask(); }
    // name descriptive: set when the HP is used up (0x803112F8)
    bool IsUntargetable() const {
        return (mCharaFlags & CHARA_FLAG_UNTARGETABLE) == CHARA_FLAG_UNTARGETABLE;
    }
    // name descriptive
    int IsReviving() const { return mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_REVIVAL; }
    // Inlined in GameEventScript::ExecComOptionParts, name descriptive. The version that is not const uses the
    // operator[] at 0x80339F24: it stands in front of SetUntargetable behind EnemyQuarkSecond::Execute, so a
    // header mentions it before.
    const EquipItemData* GetProtectorItem(int index) const {
        return index < (int)mProtectors.size() ? mProtectors[index] : 0;
    }
    EquipItemData* GetProtectorItem(int index) { return index < (int)mProtectors.size() ? mProtectors[index] : 0; }

    // Inlined in at least 7 places, always these two steps (0x8030C1F8, 0x80246D90, 0x802474C8, 0x802C68DC,
    // 0x802D6EFC, 0x802DD938, 0x802DDAF8). The name is descriptive.
    void ResumeTask() {
        SetTaskPause(0);
        if (IsInactive()) {
            mInactive = 0;
        }
    }

    // Inlined in chr::ControlThrustForQuarkStand::Execute and chr::ControlShoot::ControlShoot,
    // whose registers show a call.
    const db::Skill* GetSkill() const { return mSkill; }
    int GetShootCount() const { return mShootCount; }
    bool IsOnPath() const { return mPathIndex >= 0 && mPathEnabled; }  // inlined, name descriptive
    // 0x8013C480 where it is not inlined, name descriptive
    bool IsLiving() const { return IsRunningAlive() && !IsReviving(); }
    // The same check through IsFrozenOrPaused, inlined in gmk::BulletPoint::Execute, gmk::ListAliveCharas,
    // 0x805AE5EC and 0x80258CE4: the code differs from IsLiving.
    // The name is descriptive.
    bool IsAlive() const {
        return !IsFrozenOrPaused() && (mStatus.mCondition & CharaStatus::COND_DEAD) != CharaStatus::COND_DEAD &&
               !IsReviving();
    }

    // The same check as IsLiving, but both task flags are tested directly. Inlined twice in PickTask::Execute;
    // the names are descriptive.
    bool IsTaskActive() const {
        return (mFlags & TASK_FLAG_FREEZE) != TASK_FLAG_FREEZE && (mFlags & TASK_FLAG_PAUSE) != TASK_FLAG_PAUSE;
    }
    bool IsActiveChara() const { return IsTaskActive() && !IsDead() && !IsReviving(); }

    // The members are public because code outside the class hierarchy (the chr controls,
    // the managers, Event::Actor, the camera) loads and stores them directly.
    // The comment of a member names the text (debug label, word of the character file) that proves its name.
    // The names of the other members are descriptive, unless their comment says something else.
    int mType;                              // +0x48, constructor argument 2
    int mPrevType;                          // +0x4C, mType before the last SetType, never read
    int mCharaId;                           // +0x50, constructor argument 3;
                                            // files are "ch%04d_%02d" of id / 100, id % 100
    atn::MindowsScopePtr mMindowsFolder;    // +0x54, debug folder, removed by the destructor (0x80136508)
    int mScriptID;                          // +0x58, debug label "ScriptID"; number shown after the name ("%s [%d]")
    CharaParam* mParam;                     // +0x5C, looked up by name (db::GetCharaParam)
    const db::CharaIdTable* mIdTable;         // +0x60, record for mCharaId (0x8020924C)
    const db::AITable* mAITable;              // +0x64, one of mAITables (0x80154C08)
    const db::AITable* mAITables[5];           // +0x68, results of FindAITable
    const db::VoiceTable* mVoiceTable;           // +0x7C, result of GetVoiceTable, sizeof 0x17C
    int mUnique;                             // +0x80
    atn::LH_Binary mModelFile;              // +0x84, text of the model, read by ParseModelFile
    atn::LH_MotionSet mMotionSet;           // +0x8C
    atn::LH_MotionSet mMotionSetEx;         // +0x98
    atn::LH_Binary mMotionFile;             // +0xA4, text of the motions, read by ParseMotionFile
    int mLoadState;                         // +0xAC, LOAD_STATE_
    // atn::Model, sizeof 0x3D0, constructor 0x80096E94 and destructor 0x800971D4.
    atn::Model mModel;                      // +0xB0
    atn::ModelMaterialSet* mMaterialSet;    // +0x480, owned, never created
    int mBaseMotions[BASE_MOTION_NUM];           // +0x484, motion ids
    atn::Vector3 mMotionSpeeds;                   // +0x500, scaled as a vector at 0x8026FF60
    float mGuardMotionSpeed;                          // +0x50C
    int mWaitMotionNo;                            // +0x510
    float mPresetMotionSpeedRatio;          // +0x514
    const atn::Motion* mPrevMotion;             // +0x518, motion of the set 0 at the last update
    float mPrevMotionFrame;                          // +0x51C
    int mNeckNodeNo;                            // +0x520, node index found by name, initially -1
    int mReferenceNodeNo;                            // +0x524, node index found by name
    atn::Vector3 mPosition;                 // +0x528, debug label "position"
    atn::Vector3 mRotation;                 // +0x534, debug label "rotation"
    atn::Vector3 mScale;                    // +0x540, debug label "scale"
    unsigned int mCharaFlags;               // +0x54C, bit flags; CHARA_FLAG_INVINCIBLE has the debug label "invincible"
    atn::Vector3 mSavedPosition;            // +0x550, copy of mPosition
    int mCtrlMode;                          // +0x55C, debug label "ctrlMode"
    int mCtrlModeSub;                       // +0x560, "Sub:%d" of the debug text, stored with mCtrlMode
    int mPrevCtrlMode;                      // +0x564, mCtrlMode before the last change
    float mMoveSpeed;                       // +0x568, debug label "moveSpeed"
    float mTurnRate;                        // +0x56C
    float mInertia;                         // +0x570, "inertia %.2f" of the debug text
    atn::Vector3 mVelocity;                 // +0x574
    float mTurnTwist;                       // +0x580
    float mLeanTwist;                       // +0x584
    float mWallPushBack;                    // +0x588
    int mActionMode;                        // +0x58C, debug label "ActionMode"
    int mHitId;                             // +0x590, number of the attack, from BattleTask::GetHitId
    int mRestHitNum;                        // +0x594
    int mHitCount;                          // +0x598
    unsigned char mIsAttackNext;            // +0x59C
    unsigned char mIsMultiAttack;           // +0x59D
    unsigned char mIsStrongAttack;          // +0x59E, the attack hits with one more step of power
    unsigned char mIsGuardCounter;          // +0x59F, SKILL_ID_GUARD_COUNTER or GUARD_COUNTER_ENEMY
                                            // "ガードカウンター"
    float mAttackPowerRate;                 // +0x5A0
    atn::Vector3 mColliOffset;              // +0x5A4, collision centre relative to mPosition
    float mCollisionRadius;                 // +0x5B0, first value of the word "COLLISION"
    float mCollisionHeight;                 // +0x5B4, second value of the word "COLLISION"
    // atn::ColliCapsule, sizeof 0x58 (vtable 0x80777630).
    // Inside it: +0x5C0 flags, +0x5C4 owner (this), +0x5F4 start, +0x600 end, +0x60C radius.
    atn::ColliCapsule mColliCapsule;        // +0x5B8
    int mNoCollisionCount;                  // +0x610, counter
    atn::Sphere mColliSphere;               // +0x614, sphere at the lower end of
                                            // mColliCapsule (0x8014DC28 passes it as a Sphere)
    atn::SimpleVector<DamageSphere> mDamageSpheres;  // +0x624
    int mFallCount;                         // +0x630, counter
    int mFloorAttribute;                    // +0x634
    const db::Skill* mSkill;                // +0x638, looked up by id (db::GetSkill)
    const db::Skill* mPrevSkill;            // +0x63C, previous mSkill
    int mShootWait;                         // +0x640, timer
    int mShootWaitMax;                      // +0x644
    Arms* mMainArms;                        // +0x648, one of mArms
    Arms* mSubArms;                         // +0x64C, one of mArms
    atn::static_vector<Arms*, 8> mArms;     // +0x650
    int mArmsNo;                            // +0x674, debug label "ArmsNo", index, initially -1
    Arms* mTempArms;                        // +0x678, owned
    Arms* mTempSubArms;                     // +0x67C, owned
    boost::array<Protector*, 8> mProtectorParts;  // +0x680, owned objects (destructor 0x805638C0)
    int mVisibleParts;                      // +0x6A0
    atn::static_vector<EquipItemData*, 4> mProtectors;  // +0x6A4, the PROTECTOR and EQUIP lines (ParseModelFile)
    atn::Vector3 mPushVelocity;             // +0x6B8
    int mUnk6C4[3];                         // +0x6C4, never used
    atn::static_vector<DamageInfo, 32> mDamageInfos;  // +0x6D0
    CharaStatus mStatus;                    // +0x7D4
    int mMissingMotionFlags;                // +0xC10, parameter flags for motions that the character does not have
    atn::Vector3 mHideDirection;            // +0xC14
    // +0xC20..+0xC48 is filled from one hide point record by CharaTask::StartHide.
    atn::Vector3 mHideStart;                // +0xC20
    atn::Vector3 mHideEnd;                  // +0xC2C
    int mHideStartNo;                       // +0xC38, one-based index
    int mHideEndNo;                         // +0xC3C, one-based index
    int mHideEdgeKind;                      // +0xC40, mKind of the edge that it hides at
    unsigned int mHideFlags;                         // +0xC44
    int mHideSide;                          // +0xC48
    int mHideFrame;                         // +0xC4C, counter
    int mAiType;                            // +0xC50, starts as the constructor's argument 2
    int mAiNo;                              // +0xC54
    CharaAIData mAIData;                    // +0xC58
    int mTeam;                            // +0xF14
    int mPrevTeam;                            // +0xF18, previous mTeam
    atn::Matrix3x4* mAttachMatrix;                // +0xF1C, copied by 0x80199AFC, written by 0x801A9B80, not owned
    atn::Matrix3x4 mWaterMatrix;                 // +0xF20
    CharaTask* mDragger;                     // +0xF50
    CharaTask* mDragTarget;                     // +0xF54
    int mGuardFrame;                            // +0xF58, counter
    int mNoGuardFrame;                            // +0xF5C, counter
    ProgramAction mProgramAction;               // +0xF60
    CharaTask* mSkillTarget;                     // +0xF7C
    boost::scoped_ptr<chr::ControlBase> mControl;  // +0xF80. 0x800EE4D8 and 0x80158CA4 test it through a pointer to
                                            //        member, as the boost class does; get is 0x800E6104
    int mBetrayTime;                        // +0xF84, timer
    atn::Vector3 mStoneOffset;              // +0xF88
    int mStoneTime;                         // +0xF94, timer reset from mStoneTimeMax
    int mStoneTimeMax;                      // +0xF98
    int mDissolveTime;                      // +0xF9C, frames that are left until it is dissolved
    int mDissolveTimeMax;                   // +0xFA0, start value of mDissolveTime
    atn::Vector3 mAimDirection;             // +0xFA4
    int mReloadTime;                        // +0xFB0, timer
    int mShootCount;                        // +0xFB4
    float mChantFrame;                      // +0xFB8
    float mChantTime;                       // +0xFBC
    CharaTask* mLookTarget;                 // +0xFC0
    CharaTask* mLockOnTarget;               // +0xFC4
    AttractHateParam mAttractHateParam;     // +0xFC8
    CharaTask* mComboAttacker;              // +0xFDC, attacker set by SetComboParam
    int mComboTime;                         // +0xFE0, timer set by SetComboParam
    int mComboCount;                        // +0xFE4, counter set by SetComboParam
    CharaTask* mAttackers[16];              // +0xFE8, the characters that attack this one
    int mAttackedMax;                       // +0x1028, debug label "attackedMax"
    int mTargetedNum;                       // +0x102C
    CharaPointMove mPointMove;              // +0x1030
    CharaSightControl mSightControl;        // +0x10D8
    atn::LipSyncControl mLipSyncControl;    // +0x1154, its callback is 0x80218260
    CharaFaceControl mFaceControl;          // +0x1188
    gmk::Cannonball* mCannonball;              // +0x1208, the ball in its hands (chr::ControlCannonLift), not owned
    SkillEffect* mAppliedEffects[4];               // +0x120C, effects that apply to this character (SkillEffect::Start)
    boost::scoped_ptr<atn::EfpFile> mEfp;      // +0x121C, 0x80244574 stores an atn::EfpFile
    CharaMotionCommand mMotionCommand;      // +0x1220
    unsigned int mMotionMoveFlags;          // +0x1254, bits: take translation, rotation, scale out of the motion
    float mSkillEffectScale;                // +0x1258
    atn::static_vector<SurroundChara, 8> mSurroundCharas;  // +0x125C
    int mSurroundWait;                      // +0x12A0, timer
    // Both words are written one bit at a time (0x801354B4 clears or sets each bit with its own instruction).
    unsigned int mHide : 1;        // +0x12A4, "Hide:%d" of the debug text, 0x801829B4 also tests mHideSide when set
    unsigned int mHideLow : 1;     // cleared by CharaTask::ClearAiAction and MoveToChara
    unsigned int mHideForward : 1;
    unsigned int mAttractHate : 1;  // getter 0x800F5300
    unsigned int mAttractHateCharging : 1;  // cleared when the charge of the attracted hate ends; stops walking and
                                            // looking; never set
    unsigned int mShowStatus : 1;  // GameUI shows its status
    unsigned int mInactive : 1;  // not in the game: dead and gone, or before it appears
    unsigned int mSightEnabled : 1;
    unsigned int mEventStone : 1;  // +0x12A5, an event action turns it to stone
    unsigned int mBoss : 1;
    unsigned int mNoMagicCircle : 1;  // magic circles do not work on it
    unsigned int mScreenColored : 1;
    unsigned int mSavedColorMatrixEnabled : 1;
    unsigned int mModelEfpPlaying : 1;
    unsigned int mPlayerEfpPlaying : 1;  // the model effect of db::PLAYER_TYPE_ELZA is on (0x80376150)
    unsigned int mIsRevivable : 1;  // the death is not final
    unsigned int mDeadDone : 1;    // +0x12A6
    unsigned int mMovedAfterHideSide : 1;  // it moved since it looked out of the wall; the camera follows it then
    unsigned int mVaryCollisionRadius : 1;  // third number of COLLISION is 0
    unsigned int mNoCollision : 1;  // fourth value of the word "COLLISION"
    unsigned int mCarried : 1;
    unsigned int mSurrounded : 1;
    unsigned int mGuardHeldLong : 1;  // never read
    unsigned int mTimedDissolve : 1;  // mDissolveTime counts
    unsigned int mSkipBlend : 1;   // +0x12A7
    unsigned int mCrouch : 1;      // "Crouch:%d" of the debug text, stored by SetCrouch, getter 0x801479D8
    unsigned int mGuard : 1;       // "Guard:%d" of the debug text, cleared by chr::ControlLookAround
    unsigned int mGuardStance : 1;  // the guard button is held, also without a guard
    unsigned int mInWater : 1;     // tested by ChaseManager::Execute
    unsigned int mRemote : 1;
    unsigned int mNetMoved : 1;
    unsigned int mAutoClimb : 1;  // climbs a ladder without the stick while the map changes
    bool GetAutoClimb() const { return mAutoClimb; }  // inlined in 0x803A98EC; the name is descriptive
    unsigned int mCircleCombo : 1;  // +0x12A8
    unsigned int mCircleDamageUp : 1;  // in a magic circle that makes its attacks 1.5 times as strong
    unsigned int mHasBodyDamageSphere : 1;
    unsigned int mWaterEffectPlaying : 1;
    unsigned int mHairBackControl : 1;  // word "HAIR_BACK_CONTROL"
    unsigned int mNoBackHairControl : 1;  // the motion does not need it (NeedsBackHairControl)
    unsigned int mUseMapBrightness : 1;  // word "USE_MAP_BRIGHTNESS"
    unsigned int mAiming : 1;
    unsigned int mUnk12A9_80 : 1;       // +0x12A9, never read
    unsigned int mReleaseTextures : 1;  // CharaManager::Draw releases the textures and clears it
    unsigned int mTempArmsLoading : 1;
    unsigned int mTexturesLoaded : 1;  // set and cleared by gs::Command::COMMAND_LOAD_CHARA and COMMAND_RELEASE_CHARA
    unsigned int mAimFromLeftShoulder : 1;
    unsigned int mCurseEffectPlaying : 1;
    unsigned int mHasCrossbow : 1;  // has a crossbow next to the sword; set by the constructor of BattleCharaTask
    unsigned int mProvoking : 1;  // action 8 of TacView: attracts attacks and guards from all sides
    unsigned int mAllowMagicCircle : 1;  // +0x12AA, a boss that magic circles do work on
    unsigned int mPathEnabled : 1;
    unsigned int mDrawCountDown : 1;
    unsigned int mUseMotionCallback : 1;
    unsigned int mIsHomingTarget : 1;  // the magic of ControlMagic follows this character
    unsigned int mIsFirstMagic : 1;  // no magic was used yet
    unsigned int mSwallowed : 1;  // inside of the spider (Em202MothersSpider)
    unsigned int mHasChanted : 1;  // copy of ControlMagic::mChanted, goes over the network
    unsigned int mMapEfpEnabled : 1;  // +0x12AB
    unsigned int mNoDirectionTarget : 1;  // FindTargetInDirection can leave it out
    // the second weapon is not turned; set by the constructor of BattleCharaTask for ids 700017 and 700018
    unsigned int mNoSubArmsTurn : 1;
    unsigned int mNoDetect : 1;
    unsigned int mNoCull : 1;
    unsigned int mForceCrouch : 1;
    unsigned int mTransparent : 1;  // drawn with atn::Material::MODE_SEMI_Z_PRE_PASS; takes no items and uses no skills
    unsigned int mIgnoreCharaColli : 1;
    // +0x12AC, +0x12B4 and +0x12B8 are read from a "RANDOM_MOTION" line, +0x12C0 from "WAIT_OFFSET".
    int mRandomMotionType;                           // +0x12AC
    int mRandomMotionCount;                           // +0x12B0, counter
    int mRandomMotionInterval;                           // +0x12B4
    int mUpperRandomMotionInterval;                           // +0x12B8
    int mUpperRandomMotion;                           // +0x12BC
    int mWaitOffset;                        // +0x12C0
    int mUnk12C4;                           // +0x12C4, counted down in each frame; nothing starts it
    int mNoticeMarkTime;                    // +0x12C8, frames that the mark over the head is larger
    float mSpreadReduction;                 // +0x12CC, part of the spread that is left out, goes down in 90 frames
    atn::static_vector<BufferedSkill, 8> mBufferedSkills;  // +0x12D0
    unsigned int mSkillEffectFlags;             // +0x1374
    int mUnk1378;                           // +0x1378, never used
    unsigned int mPointFlags;                      // +0x137C, bit flags
    int mVoiceWait;                         // +0x1380, timer
    int mLastVoice;                         // +0x1384
    short mAttractAiTime;                   // +0x1388, frames since the hate state started, counted down from 450
    short mAttractReactWait;                // +0x138A, frames without a new reaction to an attracted hate
    unsigned int mProvokeStartTime;                  // +0x138C, GameTask::mPlayTime when mProvoking was set
    int mUpdateCount;                       // +0x1390, counter, starts at a random value
    SteerVehicle* mSteerVehicle;              // +0x1394, owned 0x90-byte object (constructor 0x80135284(this))
    int mMapEfpWait;                        // +0x1398, timer
    CharaTask* mCarriedChara;               // +0x139C
    atn::Vector3 mExplosionPosition;        // +0x13A0
    int mWallRunCount;                      // +0x13AC, counter
    CharaTask* mLastAttacker;               // +0x13B0
    float mUnk13B4;                         // +0x13B4, never read
    atn::Vector3 mPrevPositions[2];         // +0x13B8, mPosition of this and the previous update
    float mPrevRotationsY[2];               // +0x13D0, mRotation.y of this and the previous update
    atn::Vector3 mNetMove;                  // +0x13D8, correction added to mPosition in the network game
    float mNetTurn;                         // +0x13E4
    atn::Vector3 mNetReferenceTranslation;  // +0x13E8
    int mBrightness;                        // +0x13F4
    int mPushCount;                         // +0x13F8, timer
    CharaTask* mSeatChara;                  // +0x13FC
    atn::SimpleVector<int> mPathPoints;     // +0x1400, option "path=" of the scene point: ids of its gs::WarpPoint
    int mPathIndex;                         // +0x140C, index into mPathPoints, or -1
    float mSkillSoundVolume;                // +0x1410
    atn::SoundHandle mSkillSound;           // +0x1414
    int mFreezeFrame;                       // +0x1418
    float mCharaHitTime;                    // +0x141C
    float mDissolveHeight;                  // +0x1420
};

#endif  // CHARATASK_H
