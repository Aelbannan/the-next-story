#include "LastCocoonImago.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <string.h>
#include <wchar.h>

#include "BattleTask.h"
#include "Config.h"
#include "Event/CommonData.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Camera.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"
#include <boost/tokenizer.hpp>
#include "chr/ControlBase.h"
#include "chr/ControlStickByQuark.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"
#include "gs/NpcSetPoint.h"

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Nodes and radius of one damage sphere. The names are descriptive.
struct DamageSphereNode {
    const char* mStart;
    const char* mEnd;
    const char* mMaterial;
    int mUnk0C;
    int mFlag;  // local flag that is set when the player aims at the sphere
    float mRadius;
    int mUnk18;
};

static const DamageSphereNode sDamageSphereNodes[3] = {
    {"reference", "", "", -1, -1, 25.0f, 0},
    {"head", "", "em206_body_l", 100, 200, 12.0f, 1000},
    {"spine1", "", "", -1, -1, 30.0f, 1000},
};

// Nodes and radius of one capsule. The names are descriptive.
struct CapsuleNode {
    const char* mStart;
    const char* mEnd;
    float mRadius;
};

static const CapsuleNode sCapsuleNodes[11] = {
    {"neck", "ef_eye", 8.0f},
    {"spine", "neck", 20.0f},
    {"rightleg", "rightfoot", 10.0f},
    {"rightupleg", "rightleg", 10.0f},
    {"leftleg", "leftfoot", 10.0f},
    {"leftupleg", "leftleg", 10.0f},
    {"righthand", "rightmiddle3", 10.0f},
    {"rightarm", "righthand", 10.0f},
    {"lefthand", "leftmiddle1", 10.0f},
    {"leftarm", "lefthand", 10.0f},
    {"tail1", "tail3", 15.0f},
};

// Inlined; the name is descriptive.
static inline void SetFlagOnce(int flag) {
    if (GameTask::instance_->GetLocalFlag(flag) == 0) {
        GameTask::instance_->SetLocalFlag(flag, 1);
    }
}

// Is there nothing between a point and a sphere. Like IsSightClear (0x803ABE54), without the flag for walls that let
// the sight pass and without a least distance.
static inline bool IsPointVisible(const atn::Vector3& start, const atn::Vector3& center, float radius) {
    atn::Segment segment;
    segment.mStart = start;
    segment.mEnd = center;
    float length = segment.mEnd.GetDistance(segment.mStart);
    if (!(atn::Abs(length) < FLT_EPSILON)) {
        segment.mEnd -= segment.mStart;
        segment.mEnd.Normalize();
        segment.mEnd *= length - radius;
        segment.mEnd += segment.mStart;
    }
    return atn::ColliList::GetInstance()->FindSegmentHitPosition(0, segment.mStart, segment.mEnd,
                                                                 atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0;
}

inline void LastCocoonImago::ResetAction(int action) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
}

inline void LastCocoonImago::EndAction() {
    ResetAction(ACTION_MODE_NORMAL);
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void LastCocoonImago::SetMotion(int motionNo, int loop, int force, float blendSpeed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, 0.0f, loop, force, blendSpeed, 1);
}

inline void LastCocoonImago::SetAttribute(int attribute) {
    for (int i = 0; i < 11; i++) {
        mCapsules[i].SetAttributeFlags(attribute);
    }
}

inline void LastCocoonImago::InitSphereState() {
    for (int i = 0; i < 3; i++) {
        mSphereStates[i].mUnk00 = sDamageSphereNodes[i].mUnk18;
        mSphereStates[i].mUnk04 = 0;
    }
}

inline void LastCocoonImago::StartStun(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_STUN);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_SK04A, 0, 1, 0.025f);
    atn::Vector3 back = direction.GetNormalize();
    atn::Vector3 push = direction;
    push.y *= 0.3f;
    mPushVelocity = push;
    mMoveRotation = atn::GetRotationFromDirection(-back);
}

inline void LastCocoonImago::StartDamage(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_DAMAGE);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_DMA00, 0, 1, 0.025f);
    atn::Vector3 back = direction.GetNormalize();
    atn::Vector3 push = direction;
    push.y *= 0.3f;
    mPushVelocity = push;
    mMoveRotation = atn::GetRotationFromDirection(-back);
}

inline void LastCocoonImago::StartSwing(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_SWING);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_ATS00, 0, 1, 0.025f);
    mTurnDirection = direction;
}

inline void LastCocoonImago::StartJumpAttack(atn::Vector3 direction) {
    ResetAction(ACTION_MODE_JUMP_ATTACK);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_SK05A, 0, 1, 0.025f);
    mTurnDirection = direction;
}

inline void LastCocoonImago::StartThrow() {
    ResetAction(ACTION_MODE_THROW);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_SK01A, 0, 1, 0.025f);
    atn::eff::nbEffGroup(this, 1000);
    atn::EffectManager::instance_->PlayEfp(mSk023aEfp, &mModel, 1.0f);
    SetAttribute(4);
    mThrowTarget = mTarget;
}

inline void LastCocoonImago::StartDown() {
    ResetAction(ACTION_MODE_DOWN);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_DDA00A01, 0, 0, 0.1f);
    mVelocity = atn::constant::VEC3_ZERO;
}

inline void LastCocoonImago::StartFallIntoHole() {
    ResetAction(ACTION_MODE_FALL_INTO_HOLE);
    SetControlMode(CONTROL_MODE_ACTION);
    SetMotion(MOTION_ID::CH_DMA03A, 0, 1, 0.025f);
    mFallenIntoHole = true;
    mVelocity.y = 0.0f;
}

inline void LastCocoonImago::ControlAppear() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 30.0f) {
            mActionState = 1;
            SetMotion(MOTION_ID::CH_SK03A, 0, 0, 0.025f);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) > 60.0f) {
            GameTask::instance_->SetLocalFlag(90, 1);
        } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            EndAction();
        }
    }
}

inline void LastCocoonImago::ControlSwing() {
    mModel.SetMotionSpeed(0, mStatus.GetMotionSpeedRate());
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    } else if (mModel.GetMotionFrame(0) >= 57.0f && mModel.GetMotionFrame(0) <= 65.0f) {
        const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_IMAGO_SWING);
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
        if (mDebugDisp != 0) {
            atn::DrawHelper::instance_->DrawLineSphere(
                mPosition, mStatus.mBaseParam.mRange + skill->mEffect.mRange, 0.0f, 0xFFFF0000);
        }
    }
}

inline void LastCocoonImago::ControlFallIntoHole() {
    float y = mPosition.y;
    atn::Vector3 target = mGimmick28120->GetPosition();
    mPosition = atn::Lerp(mPosition, target, 0.1f);
    mPosition.y = y;
    mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    mPosition.y += mVelocity.y;
    if (mPosition.y < -20.0f) {
        mPosition.y = -20.0f;
        mVelocity.y = 0.0f;
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
}

inline void LastCocoonImago::ControlBeforeThrow() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        StartThrow();
    }
}

inline void LastCocoonImago::ControlLockOn() {
    switch (mMarkType) {
        case 1:
            if (mMarkAimed == 0) {
                ShowTargetMark(mTargetSphereIndex);
            }
            break;
        case 2:
            for (int i = 0; i < 2; i++) {
                ShowTargetMark(i);
            }
            break;
    }
}

LastCocoonImago::LastCocoonImago(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mTarget(0), mActionState(0), mActionTimer(0), mUnk14C4(0), mAttackCount(5),
      mTargetSphereIndex(1), mMarkType(1), mMarkAimed(0), mIsSecondPhase(0), mUseJumpAttack(0), mGimmick28120(0),
      mGlowTimer(0), mFallenIntoHole(false), mDebugDisp(0), mUnk1988(40.0f) {
    mBoss = 1;
    Event::String path("database/chara/special/");
    Event::String name("db_last_cocoon.csv");
    Event::String text(point->mUserData);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "db_name=", 8) == 0) {
            name = it->c_str() + 8;
        }
    }
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mSk023aEfp.LoadRequest("ef_sk023a.efp");
    mGimmick28060 = 0;
    mGimmickPosition = atn::constant::VEC3_ZERO;
    mGimmickRadius = 30.0f;
    mGimmickHitCount = 0;
    mGimmickFallTimer = 0;
    mCamera.LoadRequest("camera/battle/cm000_em206_00.xsca");
    mUc030Efp.LoadRequest("ef_uc030.efp");
    mUseHateLinePosition = 1;
}

bool LastCocoonImago::Query() {
    if (!IsLoading() && !mSk023aEfp.IsLoading() && !mParamFile.IsLoading() && !mCamera.IsLoading() &&
        !mUc030Efp.IsLoading()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_DIZZY | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        atn::MindowsFolder* folder = mMindows.CreateFolder("LastCocoonImago");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0) {
            if (GameTask::instance_->GetCurrentScene() != 0) {
                mPoint2 = GameTask::instance_->GetCurrentScene()->FindPoint(2);
            }
        }
        mTurnRate = 0.02f;
        mCollisionRadius = 25.0f;
        mCollisionHeight = 120.0f;
        for (int i = 0; i < 11; i++) {
            mCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
            mCapsules[i].SetOwner(this);
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
        }
        mGimmickSphere.SetFlags(atn::ColliBase::FLAG_ACTIVE | atn::ColliBase::FLAG_CHARA);
        mGimmickSphere.SetOwner(this);
        UpdateCollision();
        InitSphereState();
        return true;
    }
    return false;
}

void LastCocoonImago::Execute() {
    if (mGimmick28060 == 0) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->GetId() == 28060 && gimmick->GetNo() == 100) {
                mGimmick28060 = gimmick;
                mGimmickPosition = gimmick->GetPosition();
                break;
            }
        }
    }
    if (mGimmick28120 == 0) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmick->GetId() == 28120 && gimmick->GetNo() == 1) {
                mGimmick28120 = gimmick;
                break;
            }
        }
    }
    mTarget = mAIData.mTarget;
    if (mTarget == 0) {
        mAIData.mTarget = mTarget = PlayerManager::instance_->GetCharaTop();
    }
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_APPEAR) {
            ControlAppear();
        }
    } else {
        if (mTarget != 0) {
            switch (mActionMode) {
                case ACTION_MODE_APPEAR:
                    ControlAppear();
                    break;
                case ACTION_MODE_STUN:
                    UpdateStun();
                    break;
                case ACTION_MODE_DAMAGE:
                    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                        EndAction();
                    }
                    TurnAndMove(mMoveRotation, 0.0f, mMoveSpeed);
                    break;
                case ACTION_MODE_SWING:
                    ControlSwing();
                    break;
                case ACTION_MODE_JUMP_ATTACK:
                    UpdateJumpAttack();
                    break;
                case ACTION_MODE_THROW:
                    ControlThrow();
                    break;
                case ACTION_MODE_THRUST_DAMAGE:
                    UpdateThrustDamage();
                    break;
                case ACTION_MODE_DOWN:
                    UpdateDown();
                    break;
                case ACTION_MODE_BEFORE_THROW:
                    ControlBeforeThrow();
                    break;
                case ACTION_MODE_FALL_INTO_HOLE:
                    ControlFallIntoHole();
                    break;
                case ACTION_MODE_DEAD:
                    ControlDead();
                    break;
                case ACTION_MODE_NORMAL:
                default:
                    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                        SetControlMode(CONTROL_MODE_ACTION);
                        MoveToChara(mTarget, -1.0f, 0);
                    }
                    MoveToTarget();
                    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                        SelectAction();
                    }
                    break;
            }
        }
        ControlLockOn();
        UpdateMaterialColor();
        if (mIsSecondPhase == 0 && GameTask::instance_->GetLocalFlag(206) == 2) {
            mIsSecondPhase = 1;
        }
        if (mGimmickFallTimer > 0) {
            mGimmickFallTimer++;
            if (mGimmickFallTimer > 150) {
                SetFlagOnce(209);
            }
        }
    }
    if (mFallenIntoHole && mActionMode != ACTION_MODE_FALL_INTO_HOLE) {
        mPosition.y = -20.0f;
    }
    UpdateStatus();
    Update();
    BreakTouchedGimmicks();
    if (!mFallenIntoHole && mPoint2 != 0) {
        atn::Vector3 difference = mPoint2->mPosition - mPosition;
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 15.0f * 15.0f && mGimmick28120->GetState() == 2) {
            gmk::ScriptParam param(3);
            mGimmick28120->ScriptTrigger(&param);
            StartFallIntoHole();
        }
    }
}

void LastCocoonImago::Damaged(AttackInfo& info, int unused) {
    if (mActionMode == ACTION_MODE_THRUST_DAMAGE && info.mSkill->mId != db::SKILL_ID_THRUST_LAST_COCOON) {
        return;
    }
    if (info.mDamageSphereNo == 3) {
        if (mGimmick28060->mState < 3 || mGimmick28060->mState > 4) {
            mGimmickHitCount++;
            if (mGimmickHitCount > 3) {
                gmk::ScriptParam param;
                atn::Vector3 difference = mPosition - mGimmickPosition;
                if (difference.GetLengthXZ() < 30.0f) {
                    param.mState = 3;
                    StartDown();
                } else {
                    param.mState = 4;
                    mGimmickFallTimer = 1;
                }
                mGimmick28060->ScriptTrigger(&param);
                mGimmickSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            } else {
                gmk::ScriptParam param;
                param.mState = mGimmickHitCount % 2 == 0 ? 2 : 6;
                mGimmick28060->ScriptTrigger(&param);
                SetFlagOnce(211);
            }
        }
        return;
    }
    info.mForce *= 0.0f;
    if (mActionMode == ACTION_MODE_DOWN || mActionMode == ACTION_MODE_THRUST_DAMAGE) {
        info.mFlags |= AttackInfo::FLAG_CRITICAL;
    } else if (!mStatus.IsDefenseDown() && !info.mSkill->mCondition.Check(CharaStatus::COND_GUARD_BREAK)) {
        info.mFlags |= AttackInfo::FLAG_GUARDED;
    }
    if (info.mDamageSphereNo == 1) {
        info.mFlags |= AttackInfo::FLAG_HEAD_SHOT;
        info.mFlags &= ~AttackInfo::FLAG_GUARDED;
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mUc030Efp, &mModel, 1.0f);
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void LastCocoonImago::DamagedSub(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_THRUST_DAMAGE) {
        return;
    }
    if (mActionMode == ACTION_MODE_DOWN) {
        if (IsDead()) {
            StartEnd();
        }
        return;
    }
    if (IsDead()) {
        StartEnd();
        return;
    }
    if (info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        atn::Vector3 direction = info.mDirection * 0.5f;
        if (mIsSecondPhase != 0) {
            SetFlagOnce(207);
            direction = mPoint2->mPosition - mPosition;
            direction.y = 0.0f;
            direction.Normalize();
            direction *= 0.5f;
        }
        if (!mFallenIntoHole) {
            StartStun(direction);
        }
    } else if (info.mDamageSphereNo == 1) {
        if (info.mSkill->mEffect.mKnockBackPower >= 3 && mActionMode != ACTION_MODE_STUN) {
            atn::Vector3 direction = info.mDirection * 5.0f;
            direction.y = 0.0f;
            if (mIsSecondPhase != 0) {
                direction *= 0.1f;
            }
            if (!mFallenIntoHole) {
                StartDamage(direction);
            }
        }
        mSphereStates[1].mUnk04 = 15;
    }
    if (mIsSecondPhase == 0 && mStatus.GetHPRate() < 0.7f) {
        SetFlagOnce(206);
    }
}

atn::Vector3 LastCocoonImago::GetTargetPosition(int kind) const {
    atn::Vector3 position = mPosition;
    if (kind == 0) {
        position = mPosition;
    } else if (mMarkAimed != 0 && mActionMode != ACTION_MODE_THRUST_DAMAGE) {
        position = mDamageSpheres[mTargetSphereIndex].mPosition;
    }
    return position;
}

bool LastCocoonImago::HasWeakPoint(wchar_t* name) const {
    if (BattleTask::instance_ != 0 && BattleTask::instance_->mReticleColli != &mGimmickSphere && mParam != 0 &&
        mParam->mWeakPointMessageId > 0 && GameTask::instance_ != 0) {
        const GameMessage* entry = GameTask::instance_->mSystemMessages.GetMessage(mParam->mWeakPointMessageId);
        if (entry != 0) {
            wcscpy(name, entry->mText);
            return true;
        }
    }
    return false;
}

bool LastCocoonImago::EnableCharaInfo(atn::ColliBase* colli) const {
    return colli != &mGimmickSphere;
}

void LastCocoonImago::InitDamageSphere() {
    DamageSphere sphere;
    for (int i = 0; i < 3; i++) {
        const atn::Matrix3x4* start = mModel.GetNodeMatrix(sDamageSphereNodes[i].mStart);
        const atn::Matrix3x4* end = mModel.GetNodeMatrix(sDamageSphereNodes[i].mEnd);
        if (start != 0) {
            if (end != 0) {
                sphere.mPosition = atn::Lerp(start->GetTranslation(), end->GetTranslation(), 0.6f);
            } else {
                sphere.mPosition = start->GetTranslation();
            }
            sphere.mRadius = sDamageSphereNodes[i].mRadius;
            mDamageSpheres.push_back(sphere);
        }
    }
    sphere.mPosition = mGimmickPosition;
    sphere.mRadius = mGimmickRadius;
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void LastCocoonImago::UpdateDamageSphere() {
    if (mDamageSpheres.empty()) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        if (i == 0) {
            mDamageSpheres[i].mPosition = mPosition - atn::GetFront(mRotation) * 3.0f;
            mDamageSpheres[i].mPosition.y += 0.5f * sDamageSphereNodes[i].mRadius;
        } else {
            const atn::Matrix3x4* start = mModel.GetNodeMatrix(sDamageSphereNodes[i].mStart);
            const atn::Matrix3x4* end = mModel.GetNodeMatrix(sDamageSphereNodes[i].mEnd);
            if (start != 0) {
                if (end != 0) {
                    mDamageSpheres[i].mPosition = atn::Lerp(start->GetTranslation(), end->GetTranslation(), 0.6f);
                } else {
                    mDamageSpheres[i].mPosition = start->GetTranslation();
                }
            }
        }
    }
    mDamageSpheres[3].mPosition = mGimmickPosition;
}

void LastCocoonImago::TurnAndMove(const atn::Vector3& rotation, float power, float speed) {
    if (mFallenIntoHole) {
        power = 0.0f;
    }
    atn::Vector3 position = mPosition;
    atn::Vector3 newRotation = mRotation;
    mIsWalking = 0;
    float turn = atn::NormalizeAngle(rotation.y - newRotation.y);
    float time = atn::RenderConfig::instance_->GetFrameStep();
    float y = newRotation.y;
    float turnSpeed = mTurnRate;
    float rate = atn::Abs(turn / (float)M_PI);
    rate *= 0.75f;
    turnSpeed *= 1.0f + rate;
    float rotationSpeed = turn * turnSpeed;
    y += rotationSpeed;
    if (rotationSpeed < (float)M_PI / 180.0f * 2.0f) {
        mIsWalking = 1;
    }
    newRotation.y = y;
    atn::Vector3 move(0.0f, 0.0f, 1.0f);
    move.Transform(atn::RotMatrix('y', newRotation.y));
    if (power > 1.0f / 3.0f) {
        move *= 1.0f / 3.0f * speed;
        mIsWalking = 1;
    } else {
        move *= 0.0f;
    }
    if (mActionMode != ACTION_MODE_STUN && mActionMode != ACTION_MODE_DAMAGE) {
        ControlMotion();
    }
    move.y += 2.0f * (time * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate)));
    move.x += mPushVelocity.x * MIN(1.0f, time);
    move.z += mPushVelocity.z * MIN(1.0f, time);
    move.y += mPushVelocity.y;
    mPushVelocity -= GetBrake(mPushVelocity, time);
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    if (move.y < -12.0f) {
        move.y = -12.0f;
    }
    atn::ColliResult entry;
    atn::Vector3 oldPosition = position;
    atn::Sphere shape;
    shape = mColliSphere;
    unsigned int mask = atn::ColliList::QUERY_NO_CHARA;
    mask |= GetColliMask();
    atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    mFloorAttribute = entry.mAttribute != 0 ? entry.mAttribute->mId : -1;
    atn::Vector3 moved = move + (position - oldPosition);
    float angle = 0.0f;
    if (moved.GetSquareLength() > 0.001f && power > 0.001f) {
        angle = atn::NormalizeAngle(atn::GetRotationFromDirection(moved.GetNormalize()).y - mRotation.y);
    }
    angle *= 2.0f;
    mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * angle, (float)M_PI / 3.0f), -(float)M_PI / 3.0f);
    mPosition = position;
    mRotation = newRotation;
    mLeanTwist *= 0.9f;
    mRotation.x = atn::NormalizeAngle(mRotation.x);
    mRotation.y = atn::NormalizeAngle(mRotation.y);
    mRotation.z = atn::NormalizeAngle(mRotation.z);
    mVelocity = atn::Vector3(0.0f, 0.0f, 0.0f);
    mFallCount = 0;
    mNoCollisionCount = 0;
}

void LastCocoonImago::ControlMotion() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && !mControl->EnableControlMotion()) {
        return;
    }
    if (mFallenIntoHole) {
        SetMotion(MOTION_ID::CH_DMA03B, 1, 0, 0.025f);
    } else if (mIsWalking != 0) {
        SetMotion(MOTION_ID::CH_WKN00, 1, 0, 0.025f);
    } else {
        SetMotion(MOTION_ID::CH_WTN00, 1, 0, 0.025f);
    }
}

void LastCocoonImago::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    float radius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += radius;
    atn::Vector3 start = mColliSphere.mCenter;
    atn::Vector3 end = start;
    end.y += mCollisionHeight - 2.0f * radius;
    mColliCapsule.Set(start, end, radius);
    for (int i = 0; i < 11; i++) {
        float capsuleRadius = sCapsuleNodes[i].mRadius;
        start = mModel.GetNodeMatrix(sCapsuleNodes[i].mStart)->GetTranslation();
        end = mModel.GetNodeMatrix(sCapsuleNodes[i].mEnd)->GetTranslation();
        mCapsules[i].Set(start, end, capsuleRadius);
    }
    atn::Sphere sphere;
    sphere.mCenter = mGimmickPosition;
    sphere.mRadius = mGimmickRadius;
    mGimmickSphere.SetShape(sphere);
    mHateLinePosition = mModel.GetNodeMatrix("head")->GetTranslation();
    mHateLineRadius = 13.0f;
}

void LastCocoonImago::MoveToTarget() {
    float power = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (!mStatus.IsSlow()) {
        speed *= 2.0f;
    }
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        bool isPoint = false;
        if (mIsSecondPhase != 0 && mTarget == PlayerManager::instance_->GetCharaTop()) {
            atn::Vector3 toPoint = mPoint2->mPosition - mPosition;
            atn::Vector3 toTarget = mTarget->GetPosition() - mPosition;
            toPoint.y = 0.0f;
            toTarget.y = 0.0f;
            if (toPoint.GetSquareLength() < toTarget.GetSquareLength()) {
                if (toPoint.GetSquareLength() > 5.0f * 5.0f) {
                    toPoint.Normalize();
                    toTarget.Normalize();
                    if (toPoint.Dot(toTarget) > 0.70710677f) {
                        isPoint = true;
                        power = 1.0f;
                        rotation = atn::GetRotationFromDirection(toPoint);
                    }
                } else {
                    power = 0.0f;
                    rotation = atn::GetRotationFromDirection(toPoint);
                    isPoint = true;
                }
            }
        }
        if (!isPoint) {
            atn::Vector3 direction = (mTarget->GetPosition() - mPosition).GetNormalize();
            if ((mTarget->GetPosition() - mPosition).GetLength() < 60.0f) {
                power = 0.0f;
            } else {
                power = 1.0f;
            }
            rotation = atn::GetRotationFromDirection(direction);
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    TurnAndMove(rotation, power, mMoveSpeed * speed);
}

void LastCocoonImago::SelectAction() {
    if (mTarget == 0) {
        return;
    }
    if (!mFallenIntoHole && mGimmick28120 != 0 && mGimmick28120->GetState() == 1) {
        atn::Vector3 difference = mPoint2->mPosition - mPosition;
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 18.0f * 18.0f) {
            StartJumpAttack(atn::GetFront(mRotation));
            return;
        }
    }
    int time = !mStatus.IsSlow() ? 60 : 120;
    if (mIsSecondPhase != 0) {
        time *= 2;
    }
    if (mActionTimer <= time) {
        return;
    }
    if (mAttackCount >= 5 || mActionTimer > time * 2) {
        if (mFallenIntoHole) {
            StartThrow();
        } else if (mIsSecondPhase != 0) {
            if (mUseJumpAttack != 0) {
                StartJumpAttack(atn::GetFront(mRotation));
                SetFlagOnce(210);
            } else {
                StartThrow();
            }
        } else {
            StartThrow();
        }
        mAttackCount = 0;
    } else {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 direction = target - mPosition;
        float distance = direction.GetLength();
        direction.Normalize();
        atn::Vector3 front = atn::GetFront(mRotation);
        // BUG: the angle is not converted to radians.
        if (front.Dot(direction) >= (float)cos(60.0)) {
            if (distance < 60.0f) {
                StartSwing(direction);
                mAttackCount++;
            } else if (distance < 120.0f) {
                if (!mFallenIntoHole) {
                    StartJumpAttack(direction);
                }
                mAttackCount++;
            }
        }
    }
}

inline void LastCocoonImago::Appear(const atn::Vector3& position, const atn::Vector3& offset) {
    ResetAction(ACTION_MODE_APPEAR);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 0, 1, 0.025f, 1);
    mModel.SetMotionFrame(0, 0.0f);
    mPosition = position;
    mRotation = atn::GetRotationFromDirection(offset);
    CalcBaseMatrix();
    mModel.CalcMatrixStack(0);
}

void LastCocoonImago::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    Appear(position, offset);
}

void LastCocoonImago::UpdateMaterialColor() {
    float body;
    float rightArm;
    float leftArm;
    leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(4.0f * mGlowTimer)) + 0.5f) + 0.2f;
    switch (mActionMode) {
        case ACTION_MODE_SWING:
            if (mModel.GetMotionFrame(0) < 20.0f) {
                float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
            } else if (mModel.GetMotionFrame(0) < 86.0f) {
                if (mModel.GetMotionFrame(0) < 71.0f) {
                    rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 30.0f) / 20.0f));
                } else {
                    rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 71.0f) / 15.0f));
                }
                body = rightArm;
                leftArm = 0.0f;
                mGlowTimer = 67;
            } else {
                float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 76.0f) / 30.0f);
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
                mGlowTimer = 67;
            }
            break;
        case ACTION_MODE_JUMP_ATTACK:
            if (mModel.GetMotionFrame(0) < 20.0f) {
                float rate = 1.0f - mModel.GetMotionFrame(0) / 20.0f;
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
            } else if (mModel.GetMotionFrame(0) < 65.0f) {
                if (mModel.GetMotionFrame(0) < 50.0f) {
                    rightArm = MIN(1.0f, MAX(0.0f, (mModel.GetMotionFrame(0) - 20.0f) / 20.0f));
                } else {
                    rightArm = MIN(1.0f, MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - 50.0f) / 15.0f));
                }
                body = rightArm;
                leftArm = rightArm;
                mGlowTimer = 67;
            } else {
                float rate = MIN(1.0f, (mModel.GetMotionFrame(0) - 65.0f) / 15.0f);
                body *= rate;
                rightArm *= rate;
                leftArm *= rate;
                mGlowTimer = 67;
            }
            break;
        case ACTION_MODE_THRUST_DAMAGE:
            if (mModel.GetMotionFrame(0) > 140.0f) {
                leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(64.0f * mGlowTimer)) + 0.5f) + 0.2f;
                float end = mModel.GetMotionEndFrame(0) - 120.0f;
                if (mModel.GetMotionFrame(0) > end) {
                    float rate = MAX(0.0f, 1.0f - (mModel.GetMotionFrame(0) - end) / 90.0f);
                    body *= rate;
                    rightArm *= rate;
                    leftArm *= rate;
                }
            } else {
                leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(16.0f * mGlowTimer)) + 0.5f) + 0.2f;
            }
            break;
        case ACTION_MODE_STUN:
        case ACTION_MODE_DAMAGE:
        case ACTION_MODE_DOWN:
            leftArm = rightArm = body =
                0.6f * MIN(1.0f, 0.5f * sinf(atn::math::DegreeToRadian(16.0f * mGlowTimer)) + 0.5f) + 0.2f;
            break;
    }
    atn::Color bodyColor(body, body, body, 1.0f);
    atn::Color rightArmColor(rightArm, rightArm, rightArm, 1.0f);
    atn::Color leftArmColor(leftArm, leftArm, leftArm, 1.0f);
    atn::Color white(1.0f, 1.0f, 1.0f, 1.0f);
    mModel.SetMaterialColor("em206_body_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_tail_l", bodyColor, white, white);
    mModel.SetMaterialColor("em206_rarm_l", rightArmColor, white, white);
    mModel.SetMaterialColor("em206_larm_l", leftArmColor, white, white);
    mGlowTimer++;
}

void LastCocoonImago::SetEnableExtraColli(int enable) {
    for (int i = 0; i < 11; i++) {
        if (enable != 0) {
            mCapsules[i].SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
}

void LastCocoonImago::ControlDead() {
    if (mGimmick28060->GetState() == 5 && mGimmick28060->GetCurrentModel() != 0) {
        mGimmick28060->GetCurrentModel()->SetMotionSpeed(0, 1.0f);
        if (mGimmick28060->GetCurrentModel()->GetMotionFrame(0) < 201.0f) {
            mGimmick28060->GetCurrentModel()->SetMotionFrame(0, 201.0f);
        }
    }
    if (mActionTimer == 120) {
        for (int i = 0; i < 11; i++) {
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        SetFlagOnce(205);
    } else {
        mModel.GetMotionEndFrame(0);  // the result is not used
    }
}

void LastCocoonImago::UpdateThrustDamage() {
    atn::XSCameraAnimation* anim = mCamera.GetXsca()->GetInstance(0);
    atn::Vector3 position;
    atn::Vector3 target;
    anim->GetKeyAnimVectorValue(position, atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_X,
                                atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Y,
                                atn::XSCameraAnimation::ANIM_ELEMENT_POSITION_Z, mModel.GetMotionFrame(0));
    anim->GetKeyAnimVectorValue(target, atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_X,
                                atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Y,
                                atn::XSCameraAnimation::ANIM_ELEMENT_TARGET_Z, mModel.GetMotionFrame(0));
    atn::Matrix3x4 matrix = atn::TransMatrix(mPosition);
    matrix.RotateYXZ(0.0f, mRotation.y, 0.0f);
    position.Transform(matrix);
    target.Transform(matrix);
    atn::Camera camera(GameTask::instance_->GetCamera().GetCamera());
    camera.SetPosition(position);
    camera.SetTarget(target);
    float angle = atn::math::DegreeToRadian(
        anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, mModel.GetMotionFrame(0)));
    float aspectRate = camera.mAspectRate;
    camera.SetAngleOfView(2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate));
    camera.CalcMatrix();
    if (mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0)) {
        atn::RenderManager::Order()->SetCamera(camera);
    } else {
        for (int i = 0; i < 11; i++) {
            mCapsules[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 30.0f) {
        SetFlagOnce(205);
    }
    if ((mActionState == 0 && mModel.GetMotionFrame(0) > 139.0f) ||
        (mActionState == 1 && mModel.GetMotionFrame(0) > 144.0f) ||
        (mActionState == 2 && mModel.GetMotionFrame(0) > 150.0f) ||
        (mActionState == 3 && mModel.GetMotionFrame(0) > 155.0f) ||
        (mActionState == 4 && mModel.GetMotionFrame(0) > 170.0f) ||
        (mActionState == 5 && mModel.GetMotionFrame(0) > 190.0f) ||
        (mActionState == 6 && mModel.GetMotionFrame(0) > 220.0f)) {
        mActionState++;
        atn::eff::nbEffGroup(0, 0);
        atn::EffectManager::instance_->PlayEfp(mUc030Efp, &mModel, 1.0f);
        if (mActionState % 2 == 0) {
            atn::SE::Play("SE_EM206_011", mPosition, 1.0f, 0, -1);
        }
    }
    if (mModel.GetMotionFrame(0) >= 140.0f && mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) - 10.0f) {
        atn::RenderConfig::instance_->SetMotionBlurEnabled(1);
    } else {
        atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
    }
    if (mModel.GetMotionFrame(0) >= 200.0f && !IsDead()) {
        GameTask::instance_->GetCamera().StartInterpolation(camera, 1.0f / 30.0f);
        StartDown();
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A02, 0.0f, 1, 0, 0.025f, 1);
        mActionState = 2;
        gmk::ScriptParam param(3);
        mGimmick28060->ScriptTrigger(&param);
        atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
    }
}

void LastCocoonImago::UpdateDown() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) < 60.0f) {
            atn::Vector3 position = mGimmick28060->GetPosition();
            position = atn::Lerp(position, mPosition, 0.05f);
            position.y = mGimmickPosition.y;
            mGimmick28060->SetPosition(position);
            mGimmickPosition = position;
            atn::Vector3 rotation = mGimmick28060->GetRotation();
            float turn = atn::NormalizeAngle(mRotation.y - rotation.y) * 0.05f;
            rotation.y = atn::NormalizeAngle(rotation.y + turn);
            mGimmick28060->SetRotation(rotation);
        } else {
            atn::Vector3 position = mGimmick28060->GetPosition();
            // The values read from the gimmick are overwritten at once, here and three times below.
            position = mPosition;
            position.y = mGimmickPosition.y;
            mGimmick28060->SetPosition(position);
            mGimmickPosition = position;
            atn::Vector3 rotation = mGimmick28060->GetRotation();
            rotation = mRotation;
            mGimmick28060->SetRotation(rotation);
            if (mModel.GetMotionFrame(0) >= 85.0f) {
                mActionState++;
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_GUILLOTINE_LAST_COCOON);
                atn::Vector3 hitPosition = mPosition + atn::GetFront(mRotation);
                BattleTask* battle = BattleTask::Order();
                battle->Explode(PlayerManager::instance_->GetCharaTop(), skill, battle->GetHitId(), hitPosition,
                                mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            }
        }
    } else if (mActionState == 1) {
        atn::Vector3 position = mGimmick28060->GetPosition();
        position = mPosition;
        position.y = mGimmickPosition.y;
        mGimmick28060->SetPosition(position);
        mGimmickPosition = position;
        atn::Vector3 rotation = mGimmick28060->GetRotation();
        rotation = mRotation;
        mGimmick28060->SetRotation(rotation);
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState++;
            mModel.SetMotion(0, MOTION_ID::CH_DDA00A02, 1.0f, 1, 0, 0.1f, 1);
            SetFlagOnce(208);
        }
    } else {
        mGimmick28060->GetCurrentModel()->SetMotionFrame(0, mGimmick28060->GetCurrentModel()->GetMotionEndFrame(0));
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        atn::Vector3 difference(player->GetPosition().x - mPosition.x, 0.0f, player->GetPosition().z - mPosition.z);
        if (difference.GetLength() < 80.0f) {
            int enable = player->IsNormalMode(0);
            if (player->GetCtrlMode() == CONTROL_MODE_PROGRAM && player->GetCtrlModeSub() == CTRL_SUB_ATTACK) {
                enable = 1;
            }
            difference.Normalize();
            if (difference.Dot(atn::GetFront(mRotation)) < 0.0f) {
                enable = 0;
            }
            if (enable != 0) {
                if (GameUI::instance_ != 0) {
                    GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_RIDE);
                    help.mReactionIndex = 1;
                    GameUI::instance_->mButtonRHelp = help;
                }
                if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
                    player->SetProgramControl(
                        new (MEMORY_TAG_3, "", "", 0) chr::ControlThrustForCocoon(player, this,
                                                                                  db::SKILL_ID_THRUST_LAST_COCOON));
                    StartThrustDamage();
                    if (GameUI::instance_ != 0) {
                        GameUI::instance_->ClearButtonHelp();
                    }
                }
            }
        }
    }
}

void LastCocoonImago::UpdateStun() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mStunTimer = 210;
            mActionState = 1;
            mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 1, 1, 0.025f, 1);
        }
    } else if (mActionState == 1) {
        mStunTimer--;
        if (mStunTimer < 0) {
            InitSphereState();
            mActionState = 2;
            mModel.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 0, 1, 0.025f, 1);
        }
    } else if (mActionState == 2) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            atn::Vector3 direction = atn::GetFront(mRotation);
            direction *= 15.0f;
            StartJumpAttack(direction);
            return;
        }
    }
    TurnAndMove(mMoveRotation, 0.0f, mMoveSpeed);
}

void LastCocoonImago::UpdateJumpAttack() {
    mModel.SetMotionSpeed(0, mStatus.GetMotionSpeedRate());
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        EndAction();
    }
    if (mModel.GetMotionFrame(0) >= 28.0f && mModel.GetMotionFrame(0) <= 58.0f) {
        float time = mModel.GetMotionSpeed(0) * atn::RenderConfig::instance_->GetFrameStep();
        atn::Vector3 front = atn::GetFront(mRotation);
        mPosition += front * 3.75f * time;
        float turn = time * (0.15f * (atn::GetRotationFromDirection(mTurnDirection).y - mRotation.y));
        mRotation.y = atn::NormalizeAngle(mRotation.y + turn);
        if (mModel.GetMotionFrame(0) >= 35.0f && mModel.GetMotionFrame(0) <= 46.0f) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_LAST_COCOON_IMAGO_TACKLE);
            CalcBaseMatrix();
            BattleTask::instance_->Attack(0, 0, this, skill, mHitId, 0.0f, 30, -1);
        }
    }
}

void LastCocoonImago::ControlThrow() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 104.0f) {
            mActionState = 1;
            mSpreadReduction = 0.4f;
            atn::Vector3 position = mModel.GetNodeMatrix("righthand")->GetTranslation();
            atn::Vector3 target = mThrowTarget->GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 direction = (target - position).GetNormalize();
            BattleTask::Order()->Throw(this, db::GetSkill(db::SKILL_ID_LAST_COCOON_IMAGO_SWORD), position, direction, 0,
                                       Bullet::FLAG_STAY | Bullet::FLAG_STICK, 0, 0.0f, 1.0f);
        }
    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        SetAttribute(0);
        EndAction();
    }
}

void LastCocoonImago::StartEnd() {
    bool isDown = mActionMode == ACTION_MODE_DOWN;
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, isDown ? MOTION_ID::CH_DDA00B : MOTION_ID::CH_DMA02, 0.0f, 0, 0, 0.025f, 1);
    mModel.SetMotionSpeed(0, 0.5f);
    if (isDown) {
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotionFrame(0, 200.0f);
        gmk::ScriptParam param;
        param.mState = 5;
        mGimmick28060->ScriptTrigger(&param);
    }
    mVelocity = atn::constant::VEC3_ZERO;
}

void LastCocoonImago::StartThrustDamage() {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_THRUST_DAMAGE;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00B, 0.0f, 0, 0, 0.1f, 1);
    mVelocity = atn::constant::VEC3_ZERO;
    gmk::ScriptParam param;
        param.mState = 5;
    mGimmick28060->ScriptTrigger(&param);
}

void LastCocoonImago::ShowTargetMark(int index) {
    GameTask* game = GameTask::instance_;
    atn::Sphere target;
    target.mCenter = mDamageSpheres[index].mPosition;
    target.mRadius = mDamageSpheres[index].mRadius;
    GameUI::IconInfo guide;
    if (game->GetCamera().mMode == GameCamera::MODE_SHOOT || game->GetCamera().mMode == GameCamera::MODE_CONTROL ||
        game->GetCamera().mMode == GameCamera::MODE_CROUCH) {
        atn::Segment line;
        line.mStart = game->GetCamera().mCamera.GetPosition();
        line.mEnd = game->GetCamera().mCamera.GetTarget();
        line.mEnd -= line.mStart;
        line.mEnd.Normalize();
        line.mEnd *= 800.0f;
        line.mEnd += line.mStart;
        atn::Sphere sphere = target;
        sphere.mRadius *= 1.4f;
        float distance = sphere.mCenter.GetDistance(game->GetCamera().mCamera.GetPosition());
        atn::Vector3 corner0(-target.mRadius, -target.mRadius, 0.0f);
        atn::Vector3 corner1(target.mRadius, target.mRadius, 0.0f);
        atn::Matrix3x4 matrix = game->GetCamera().mCamera.mInverseViewMtx;
        matrix.m[0][3] = 0.0f;
        matrix.m[1][3] = 0.0f;
        matrix.m[2][3] = 0.0f;
        corner0.Transform(matrix);
        corner1.Transform(matrix);
        atn::Vector3 screen0 = target.mCenter + corner0;
        screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
        atn::Vector3 screen1 = target.mCenter + corner1;
        screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
        atn::Vector2 center((screen0.x + screen1.x) * 0.5f, (screen0.y + screen1.y) * 0.5f);
        atn::Vector2 size(atn::Abs(screen0.x - screen1.x) * 0.5f, atn::Abs(screen0.y - screen1.y) * 0.5f);
        bool isLockOn = false;
        if (atn::IsOverlap(line, sphere) && IsPointVisible(line.mStart, sphere.mCenter, sphere.mRadius)) {
            isLockOn = true;
            atn::Vector3 screen(center.x, center.y, screen0.z);
            GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
            int button = Config::instance_->mUseLookKey != 0
                         ? Config::instance_->GetKeyInput().On(CharaPadData::ACTION_LOOK) : 1;
            if (button != 0 && mMarkAimed == 0 && index < 3) {
                GameTask::instance_->SetLocalFlag(sDamageSphereNodes[index].mFlag, 1);
                mMarkAimed = 1;
            }
        }
        if (!isLockOn && distance < 800.0f && IsPointVisible(line.mStart, sphere.mCenter, sphere.mRadius)) {
            atn::Vector3 screen(center.x, center.y, screen0.z);
            GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
        }
    }
}

void LastCocoonImago::BreakTouchedGimmicks() {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->GetKind() == GimmickCommon::KIND_FRAGILE_OBJECT && gimmick->IsDamageable() != 0) {
            const atn::ColliSphere* colli = static_cast<const atn::ColliSphere*>(gimmick->GetDamageColli());
            if (colli != 0) {
                bool isHit = false;
                atn::Sphere sphere = colli->GetShape();
                atn::Capsule capsule = mColliCapsule.GetShape();
                if (atn::IsOverlap(sphere, capsule)) {
                    isHit = true;
                }
                capsule = mCapsules[6].GetShape();
                if (atn::IsOverlap(sphere, capsule)) {
                    isHit = true;
                }
                capsule = mCapsules[8].GetShape();
                if (atn::IsOverlap(sphere, capsule)) {
                    isHit = true;
                }
                if (isHit) {
                    gmk::ScriptParam param;
                    param.mState = 4;
                    gimmick->ScriptTrigger(&param);
                }
            }
        }
    }
}

bool LastCocoonImago::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_THROW && 80.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 105.0f) {
        return true;
    }
    return false;
}

void LastCocoonImago::GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const {
    positions[0] = mModel.GetNodeMatrix("rightshoulder")->GetTranslation();
    positions[1] = mModel.GetNodeMatrix("spine1")->GetTranslation();
    positions[2] = mModel.GetNodeMatrix("leftshoulder")->GetTranslation();
    positions[3] = mModel.GetNodeMatrix("hips")->GetTranslation();
}

atn::Vector3 LastCocoonImago::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 position = mModel.GetNodeMatrix("head")->GetTranslation();
    position.y += 10.0f;
    return position;
}
