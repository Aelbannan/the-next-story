#include "Em403WarLion.h"

#include <boost/bind.hpp>
#include <math.h>
#include <revolution/MTX.h>
#include <stdlib.h>
#include <string.h>

#include "AttackInfo.h"
#include "BattleTask.h"
#include "Config.h"
#include "FriendManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickManager.h"
#include "GimmickCommon.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SkillEffectManager.h"
#include "Event/Sequence.h"
#include "atn/ColliBase.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/NodeChunk.h"
#include "atn/Quaternion.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "chr/ControlStickByQuark.h"
#include "db/ColliAttrTable.h"
#include "db/Skill.h"
#include "gmk/ScriptParam.h"

// Point of the scene for the jumps. The names are descriptive.
struct JumpPoint {
    int mId;
    int mFirstSide;
    int mSecondSide;
};

static const JumpPoint sJumpPoints[10] = {
    {600, 0, 0}, {605, 0, 0}, {601, 1, 0}, {609, 0, 1}, {602, 1, 0},
    {608, 0, 1}, {603, 1, 0}, {607, 0, 1}, {604, 1, 0}, {606, 0, 1},
};

inline void Em403WarLion::ResetAction(int action) {
    mActionState = 0;
    mActionTimer = 0;
    mHitId = BattleTask::instance_->GetHitId();
    mActionMode = action;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em403WarLion::SetMotion(int motionNo, float blend, int loop, int force) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, motionNo, blend, loop, force, 0.1f, 1);
}

inline void Em403WarLion::PlayDiveEffect() {
    atn::eff::nbEffGroup(this, 101);
    atn::EffectManager::instance_->PlayEfp(mBs001aEfp, &mModel, atn::Vector3(0.0f, 0.0f, 0.0f),
                                           atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f);
}

inline void Em403WarLion::StartHold() {
    ResetAction(ACTION_MODE_HOLD);
    SetMotion(MOTION_ID::CH_SK03B, 0.0f, 1, 0);
    mHoldChara->StartMatHold(&mHoldMatrix);
    mHoldHitCount = 0;
}

inline void Em403WarLion::StartHoldEnd(float speed) {
    ResetAction(ACTION_MODE_HOLD_END);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03D, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, speed);
}

Em403WarLion::Em403WarLion(atn::Task* parent, int charaId)
    : EnemyTask(parent, charaId), mBodyTurn(0.0f, 0.0f, 0.0f), mTarget(0), mUnk14C0(0), mActionState(0),
      mActionTimer(0), mMoveState(MOVE_STATE_NORMAL), mEscapeCount(0), mUnk14D4(0), mEscapePosition(0.0f, 0.0f, 0.0f),
      mEscapeRotation(0.0f, 0.0f, 0.0f), mUnk14F4(0), mHoldChara(0), mHoldHitCount(0), mUnk15D0(0), mStartAngerEnd(0),
      mStartRoomLight(0), mStartExplosion(0), mEscapeNotified(0), mJumpNotified(0), mHoldNotified(0), mAngryTimer(0),
      mAngryHitCount(0), mDizzyHitCount(0), mDebugDisp(0) {
    mBoss = 1;
    mStatus.mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION);
    mJumpCurve.Clear();
    mBs001aEfp.LoadRequest("/effect/ef_bs001a.efp");
    mUseHateLinePosition = 1;
}

Em403WarLion::~Em403WarLion() {}

bool Em403WarLion::Query() {
    bool result = true;
    if (IsLoading()) {
        result = false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        result = false;
    }
    if (mBs001aEfp.IsLoading()) {
        result = false;
    }
    if (result) {
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP |
                                    CharaStatus::COND_WEAK_SLOW | CharaStatus::COND_BETOBETO;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_SLIP;
        mTurnRate = 0.125f;
        mMotionSpeeds.x = 0.8f;
        mMotionSpeeds.z = 1.0f;
        mModel.SetNodeCallback(boost::bind(&Em403WarLion::NodeCallback, this, _1, _2));
        mModel.AddCallbackNode("neck");
        mModel.AddCallbackNode("waist");
        mModel.SetMotionCallback(boost::bind(&Em403WarLion::MotionCallback, this, _1, _2));
        atn::Vector3 limit((float)M_PI / 4, (float)M_PI / 5, 0.0f);
        mSightControl.SetMaxAngle(limit);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

// Removed by the linker. Reconstructed from the texts "em403_war_lion" and "DebugDisp" at 0x80749D31, between those of
// Query and those of 0x803256F8, from the members mMindows and mDebugDisp and from Em203GreaterDaemonRed::SetMindows;
// the name and body are not proven.
void Em403WarLion::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("em403_war_lion");
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
}

void Em403WarLion::Execute() {
    mActionTimer++;
    mTarget = mAIData.mTarget;
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    bool isAngry = IsAngry();
    bool hasTarget = true;
    if (mAIData.mBattleMode == 0 || mAIData.mTarget == 0) {
        hasTarget = false;
    }
    if (!hasTarget) {
        SetControlMode(CONTROL_MODE_ACTION);
        StoreActionMode(ACTION_MODE_WAIT);
    } else {
        if (mMoveState == MOVE_STATE_NORMAL && mActionMode != ACTION_MODE_ANGER_END &&
            mActionMode != ACTION_MODE_ROOM_LIGHT &&
            mActionMode != ACTION_MODE_ESCAPE && mActionMode != ACTION_MODE_DIZZY &&
            mActionMode != ACTION_MODE_EXPLOSION && !IsAngry()) {
            int count = 0;
            atn::Vector3 escapePosition;
            float escapeRotation;
            if (FindEscapePosition(&count, &escapePosition, &escapeRotation)) {
                mEscapeCount++;
                if (mEscapeCount >= 8) {
                    mEscapePosition = FindFarPoint(&mJumpPointId, 0, 1);
                    atn::Vector3 next = GetNextPoint(mJumpPointId, 0);
                    mEscapeRotation = atn::GetRotationFromDirection(next - mEscapePosition);
                    mMoveState = MOVE_STATE_JUMPS;
                    mJumpCount = rand() % 3 + 4;
                    AdjustJumpCount(&mJumpCount, mJumpPointId);
                    mEscapeCount = 0;
                    mAttackHitId = BattleTask::Order()->GetHitId();
                } else {
                    mEscapePosition = escapePosition;
                    mEscapeRotation.Set(0.0f, escapeRotation, 0.0f);
                }
                if (mStartAngerEnd != 0) {
                    StartAngerEnd();
                    mStartAngerEnd = 0;
                } else if (mStartRoomLight != 0) {
                    StartRoomLight();
                    mStartRoomLight = 0;
                } else if (mStartExplosion != 0) {
                    StartExplosion();
                    mStartExplosion = 0;
                } else {
                    StartEscape();
                }
            }
        }
        if (mTarget != 0) {
            switch (mActionMode) {
                case ACTION_MODE_STOP:
                    UpdateStop();
                    break;
                case ACTION_MODE_NORMAL_ATTACK:
                    UpdateNormalAttack();
                    break;
                case ACTION_MODE_ANGER_END:
                    UpdateAngerEnd();
                    break;
                case ACTION_MODE_ROOM_LIGHT:
                    UpdateRoomLight();
                    break;
                case ACTION_MODE_EXPLOSION:
                    UpdateExplosion();
                    break;
                case ACTION_MODE_ESCAPE:
                    UpdateEscape();
                    break;
                case ACTION_MODE_ESCAPE_END:
                    UpdateEscapeEnd();
                    break;
                case ACTION_MODE_JUMP:
                    UpdateJump();
                    break;
                case ACTION_MODE_JUMP_END:
                    UpdateJumpEnd();
                    break;
                case ACTION_MODE_RUSH:
                    UpdateRush();
                    break;
                case ACTION_MODE_LEAP:
                    UpdateLeap();
                    break;
                case ACTION_MODE_HOLD:
                    UpdateHold();
                    break;
                case ACTION_MODE_HOLD_END:
                    UpdateHoldEnd();
                    break;
                case ACTION_MODE_HOLD_DAMAGE:
                    UpdateHoldDamage();
                    break;
                case ACTION_MODE_DIZZY:
                    UpdateDizzy();
                    break;
                case ACTION_MODE_DEAD:
                    ControlDead();
                    break;
                default:
                    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
                        SelectAction();
                    }
                    if (mActionMode == ACTION_MODE_WAIT) {
                        UpdateWait();
                    }
                    break;
            }
            mSightEnabled = 0;
            if ((mActionMode >= ACTION_MODE_NORMAL_ATTACK && mActionMode <= ACTION_MODE_RUSH) ||
                (mActionMode >= ACTION_MODE_DIZZY && mActionMode <= ACTION_MODE_EXPLOSION) ||
                mActionMode == ACTION_MODE_DEAD) {
                mSightControl.ClearTarget(0.3f);
            } else {
                mSightControl.SetTargetNode(mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
            }
            SetShowHateLine(mActionMode != ACTION_MODE_DIZZY);
        }
    }
    for (PlayerTask* player = FriendManager::GetInstance()->GetFriendTop(); player != 0; player = player->GetNext()) {
        BattleTask::HateStruct* hate = BattleTask::Order()->GetHateStruct(player);
        if (hate != 0) {
            int index = hate->GetCharaIndex(this);
            if (index >= 0) {
                if (mMoveState == MOVE_STATE_JUMPS || mMoveState == MOVE_STATE_JUMP_END) {
                    hate->mHateRate[index] = 0.0f;
                } else {
                    hate->mHateRate[index] = 1.0f;
                }
            }
        }
    }
    mBodyTurn.y *= 0.8f;
    float angle = rotation.y + mBodyTurn.y - mRotation.y;
    float limit = atn::math::DegreeToRadian(50.0f);
    if (atn::Abs(angle) > limit) {
        angle = limit * (angle / atn::Abs(angle));
    }
    mBodyTurn.y = angle;
    UpdateStatus();
    Update();
    mAngryTimer--;
    if (isAngry && !IsAngry()) {
        mStartAngerEnd = 1;
    }
    mHoldMatrix = atn::TransMatrix(0.0f, 0.0f, 10.0f);
    mHoldMatrix.RotateY((float)M_PI);
    mHoldMatrix.PreMultiply(mModel.GetMatrix());
}

void Em403WarLion::Draw() {
    DrawRegister();
    if (Config::instance_->mDrawCharaColli) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, 3.0f + mPosition.y, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)M_PI / 2, 20, 0xFFFF0000);
    }
}

void Em403WarLion::Damaged(AttackInfo& info, int unused) {
    if (info.mSkill->mId == db::SKILL_ID_DEBUG_KILL) {
        ApplyDamage(info);
        DamagedSub(info);
        return;
    }
    if (mActionMode == ACTION_MODE_ANGER_END || mActionMode == ACTION_MODE_ROOM_LIGHT ||
        mActionMode == ACTION_MODE_HOLD_DAMAGE || mActionMode == ACTION_MODE_HOLD || mActionMode == ACTION_MODE_LEAP ||
        mActionMode == ACTION_MODE_DIZZY) {
        info.mForce *= 0.0f;
    }
    if (info.mSkill->mId == db::SKILL_ID_GUARD_COUNTER) {
        ApplyDamage(info);
        DamagedSub(info);
        return;
    }
    info.mForce *= 0.0f;
    if (mActionMode == ACTION_MODE_ESCAPE && info.mSkill->mCondition.Check(CharaStatus::COND_DIZZY)) {
        info.mResult.mAmount = 0;
        info.mIsPopupShown = 1;
        return;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em403WarLion::DamagedSub(AttackInfo& info) {
    bool isReleased = false;
    if (mActionMode == ACTION_MODE_HOLD) {
        mHoldHitCount++;
        if (IsDead() || mHoldHitCount > 3) {
            isReleased = true;
        }
    } else if (mActionMode == ACTION_MODE_DIZZY) {
        mDizzyHitCount++;
    } else if (mAngryTimer > 0) {
        mAngryHitCount++;
        if (mAngryHitCount > 5) {
            mStartExplosion = 1;
            mAngryHitCount = 0;
        }
    }
    if (isReleased) {
        if (mHoldChara != 0) {
            mHoldChara->StartMatHoldRelease();
            mHoldChara = 0;
        }
        if (mActionMode != ACTION_MODE_ANGER_END && mActionMode != ACTION_MODE_ROOM_LIGHT &&
            mActionMode != ACTION_MODE_HOLD_DAMAGE) {
            mActionMode = ACTION_MODE_WAIT;
        }
    }
    if (mActionMode == ACTION_MODE_HOLD_END && mCtrlMode == CONTROL_MODE_PROGRAM) {
        mActionMode = ACTION_MODE_WAIT;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
        StartDamageReaction(mPushVelocity, -1);
    }
    if (info.mSkill->mCondition.Check(CharaStatus::COND_STOP)) {
        mStatus.SetConditionWithTime(CharaStatus::COND_DIZZY, 10, 0);
        mStatus.ClearCondition(CharaStatus::COND_STOP);
    }
    if (mStatus.CheckCondition(CharaStatus::COND_DIZZY) &&
        (info.mSkill->mCondition.Check(CharaStatus::COND_DIZZY) ||
         info.mSkill->mCondition.Check(CharaStatus::COND_STOP) ||
         (info.mAttacker != 0 && info.mAttacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_FURAFURA) != 0))) {
        ResetAction(ACTION_MODE_DIZZY);
        mStatus.ClearCondition(CharaStatus::COND_DIZZY);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 0.2f);
        mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
        mDizzyHitCount = 0;
        BattleTask::instance_->StopPiyoEfp(&mModel);
        BattleTask::instance_->PlayPiyoEfp(&mModel, &mModel);
        GameTask::instance_->SetLocalFlag(91, 1);
    }
    if (IsDead()) {
        mActionState = 0;
        mActionTimer = 0;
        mHitId = BattleTask::instance_->GetHitId();
        ClearConditionEffect();
        ClearBufferedSkills();
        ClearAiAction(0, 1, 1, 1);
        ClearChant();
        mActionMode = ACTION_MODE_DEAD;
        SetMotion(MOTION_ID::CH_DDA00A, 0.0f, 0, 0);
        if (mHoldChara != 0) {
            mHoldChara->ResetControl(0, 0, 0);
        }
        AddDefeatExp();
    }
}

atn::Vector3 Em403WarLion::GetConditionEffOffset() const {
    atn::Vector3 offset(0.0f, 0.0f, -7.0f);
    offset.Transform(atn::RotMatrix('y', mRotation.y));
    return offset;
}

void Em403WarLion::UpdateMove() {
    float speed = 0.0f;
    float moveSpeed = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_NONE || mCtrlMode == CONTROL_MODE_LOCK || mCtrlMode == CONTROL_MODE_MOTION ||
        mRemote) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_PLAYER) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (IsDead()) {
            speed = 0.0f;
            rotation = mRotation;
        } else {
            mPointMove.Update();
            atn::Vector3 direction = mPointMove.GetMoveVector();
            speed = direction.GetLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(direction.GetNormalize());
            } else {
                rotation = mRotation;
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_ACTION) {
        if (mMoveState == MOVE_STATE_NORMAL) {
            atn::Vector3 direction = mTarget->GetPosition() - mPosition;
            float distance = direction.GetLength();
            if (distance < 0.00001f) {
                rotation = mRotation;
                speed = 0.0f;
            } else {
                direction.Normalize();
                if (distance < 40.0f) {
                    speed = 0.0f;
                } else if (distance > 55.0f) {
                    speed = 0.6f;
                    atn::Vector3 difference = mAIData.GetTargetPosition(0) - mPosition;
                    rotation = atn::GetRotationFromDirection(difference);
                    rotation.y -= (float)M_PI / 4;
                } else {
                    speed = 0.6f;
                    rotation = atn::GetRotationFromDirection(direction);
                    rotation.y -= (float)M_PI / 2;
                    float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
                    if (atn::Abs(angle) >= atn::math::DegreeToRadian(75.0f)) {
                        StartTurnQuadruped(angle);
                        return;
                    }
                }
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    TurnAndMove(speed, rotation, moveSpeed, 0);
}

// CharaTask::MoveWithTurn for this enemy.
void Em403WarLion::TurnAndMove(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara) {
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    float difference = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep();
    moveSpeed *= step;
    float y = rotation.y;
    float turnRate = mTurnRate;
    float turnScale = fabsf(difference / (float)M_PI);
    turnScale *= 0.75f;
    turnRate *= 1.0f + turnScale;
    float turnAngle = difference * turnRate;
    y += turnAngle;
    rotation.y = y;
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        float limit = 0.25f;
        if (mInertia < 0.5f) {
            limit = 0.0f;
        }
        float turn = (float)__fabs(difference / (float)M_PI) - limit;
        if (turn < 0.0f) {
            turn = 0.0f;
        }
        turn /= 1.0f - limit;
        speed *= 1.0f - 1.5f * turn;
        if (speed < 0.0f) {
            speed = 0.0f;
        }
    } else {
        speed = 0.0f;
    }
    mTurnTwist += 0.25f * (0.7f * difference) - 0.4f * mTurnTwist;
    if ((float)__fabs(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x *= 0.3f;
    mVelocity.z *= 0.3f;
    atn::Vector3 move;
    move.x = mInertia * sinf(rotation.y);
    move.y = 0.0f;
    move.z = mInertia * cosf(rotation.y);
    move *= step;
    if (mInertia > 1.0f) {
        move *= 2.0f;
    }
    if (!(mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY))) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    move += mPushVelocity;
    mPushVelocity.x *= 0.8f;
    mPushVelocity.z *= 0.8f;
    mPushVelocity.y = 0.0f;
    if (mPushVelocity.GetLength() < 0.1f) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    move += mVelocity;
    if (move.y < -6.0f) {
        move.y = -6.0f;
    }
    bool isRotate = true;
    atn::Vector3 prevPosition = position;
    atn::ColliResult entry;
    atn::Sphere shape = GetColliSphere(position);
    unsigned int mask = ignoreChara ? 0x80000000 : 0;
    if (mType == TYPE_PLAYER) {
        mask |= atn::ColliAttribute::FLAG_PASS_PLAYER;
    } else if (mType == TYPE_FRIEND) {
        mask |= atn::ColliAttribute::FLAG_PASS_FRIEND;
    } else if (mType == TYPE_ENEMY) {
        mask |= atn::ColliAttribute::FLAG_PASS_ENEMY;
    }
    int hit =
        atn::ColliList::instance_->FindSphereHit(&entry, shape.mCenter, move, shape.mRadius, mask, &mColliCapsule, 0);
    position = entry.mPosition;
    position -= mColliOffset;
    position.y -= shape.mRadius;
    if (hit && prevPosition.y - position.y < 0.95f * -move.y) {
        move.y = 0.0f;
    }
    mInWater = entry.mAttribute != 0 && entry.mAttribute->mId == COLLI_ATTR_UNDERWATER;
    atn::Vector3 actual = move + (position - prevPosition);
    float angle = 0.0f;
    if (actual.GetSquareLength() > 0.001f && speed > 0.001f) {
        angle = atn::NormalizeAngle(atn::GetRotationFromDirection(actual.GetNormalize()).y - mRotation.y);
    }
    angle *= 2.0f;
    mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * angle, (float)M_PI / 3), -(float)M_PI / 3);
    mLeanTwist *= 0.9f;
    if ((mCharaFlags & CHARA_FLAG_ABOVE_ZERO) == CHARA_FLAG_ABOVE_ZERO && position.y < 0.0f) {
        position.y = 0.0f;
    }
    mPosition = position;
    if (isRotate) {
        mRotation = rotation;
    }
    mVelocity = move;
    mVelocity.x /= step;
    mVelocity.z /= step;
}

void Em403WarLion::ControlMotion() {
    if (mCrouch) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && !mControl->EnableControlMotion()) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_MOTION || mRemote) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_AI && mAIData.mActMode >= CharaAIData::ACT_MOTION_1 &&
        mAIData.mActMode <= CharaAIData::ACT_MOTION_3 && !mAIData.mActEndFlg) {
        return;
    }
    float step = atn::RenderConfig::instance_->GetFrameStep();
    float walkLength = mModel.GetMotionLength(mBaseMotions[BASE_MOTION_WALK]);
    if (0.0f == walkLength) {
        walkLength = 1.0f;
    }
    float runLength = mModel.GetMotionLength(mBaseMotions[BASE_MOTION_RUN]);
    if (0.0f == runLength) {
        runLength = 1.0f;
    }
    float walk = mMotionSpeeds.x;
    float run = mMotionSpeeds.z;
    float speed = mInertia / step;
    float blend;
    float walkSpeed;
    float runSpeed;
    if (speed < walk) {
        blend = speed / walk;
        walkSpeed = 1.0f;
        runSpeed = 0.0f;
    } else if (speed < run) {
        blend = 1.0f;
        runSpeed = 0.0f;
        walkSpeed = 1.0f + (speed - walk) / (run - walk);
    } else {
        blend = 2.0f;
        walkSpeed = 0.0f;
        runSpeed = 0.1f * (speed / run - 1.0f) + 1.0f;
    }
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 250.0f * 250.0f) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (blend < 0.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else if (blend < 1.5f) {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, walkSpeed);
        } else {
            mModel.SetMotion(0, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, runSpeed);
        }
    } else {
        mModel.SetActiveSetNum(3);
        float idleWeight = 1.0f - blend;
        if (idleWeight < 0.0f) {
            idleWeight = 0.0f;
        } else if (idleWeight > 1.0f) {
            idleWeight = 1.0f;
        }
        mModel.SetMotion(0, mBaseMotions[BASE_MOTION_WAIT], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionWeight(0, idleWeight);
        mModel.SetMotionSpeed(0, 1.0f);
        float walkWeight = 1.0f - fabsf(1.0f - blend);
        if (walkWeight < 0.0f) {
            walkWeight = 0.0f;
        } else if (walkWeight > 1.0f) {
            walkWeight = 1.0f;
        }
        mModel.SetMotion(1, mBaseMotions[BASE_MOTION_WALK], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(1, walkSpeed);
        mModel.SetMotionWeight(1, walkWeight);
        float runWeight = blend - 1.0f;
        if (runWeight < 0.0f) {
            runWeight = 0.0f;
        } else if (runWeight > 1.0f) {
            runWeight = 1.0f;
        }
        mModel.SetMotion(2, mBaseMotions[BASE_MOTION_RUN], 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(2, runSpeed);
        mModel.SetMotionWeight(2, runWeight);
    }
}

// Motion callback: turns the neck and the spine.
void Em403WarLion::MotionCallback(atn::MotionBuffer* buffers, int count) {
    for (int i = 0; i < count; i++) {
        const char* name = mModel.mLod[0].mChunk->mNodes[i]->mName;
        if (strcmp(name, "neck") == 0) {
            if (mMainArms == 0) {
                atn::Quaternion rotation;
                rotation = buffers[i].mRotation;
                rotation *= atn::RotQuaternionX(mTurnTwist - 0.7f * mLeanTwist);
                buffers[i].mRotation = rotation;
            }
        } else if (strcmp(name, "spine") == 0) {
            if (mMainArms == 0 && !mHide && !mCrouch) {
                atn::Quaternion rotation;
                rotation = buffers[i].mRotation;
                rotation *= atn::RotQuaternionX(0.9f * mTurnTwist + mLeanTwist);
                buffers[i].mRotation = rotation;
            }
        }
    }
}

// Node callback: turns the neck and the waist.
void Em403WarLion::NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (mSightControl.TurnNode(matrix, node)) {
        return;
    }
    const char* name = node.mName;
    if (strcmp(name, "neck") == 0) {
        if (mMainArms == 0) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrix('y', mTurnTwist - 0.7f * mLeanTwist));
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(name, "waist") == 0) {
        if (mCtrlMode != CONTROL_MODE_EVENT) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::EulerMatrix(0.0f, mBodyTurn.y, 0.1f * mBodyTurn.y));
            matrix->SetTranslation(translation);
        }
    }
}

void Em403WarLion::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mRadius *= 2.0f;
    atn::Vector3 offset(0.0f, 0.0f, -10.0f);
    offset.Transform(atn::EulerMatrix(mRotation));
    mColliSphere.mCenter = mPosition + mColliOffset + offset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    atn::Vector3 end;
    int nodeNo = mModel.GetNodeNoByName("tale", 0);
    if (nodeNo > -1) {
        end = atn::GetTranslation(mModel.GetPose().mNodeMtx[nodeNo]);
        end.y -= 1.0f;
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * mColliSphere.mRadius;
    }
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
    mHateLinePosition = atn::GetTranslation(*mModel.GetNodeMatrix("neck"));
    mHateLineRadius = 5.0f;
}

void Em403WarLion::InitDamageSphere() {
    DamageSphere sphere;
    sphere.mRadius = 5.0f;
    sphere.mPosition = mPosition + mColliOffset;
    sphere.mPosition.y += sphere.mRadius;
    mDamageSpheres.push_back(sphere);
    sphere.mRadius = 5.0f;
    sphere.mPosition = atn::GetTranslation(*mModel.GetNodeMatrix("tale"));
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 0;
}

void Em403WarLion::UpdateDamageSphere() {
    if (mDamageSpheres.size() != 0) {
        mDamageSpheres[0].mRadius = mColliCapsule.GetRadius();
        mDamageSpheres[0].mPosition = mColliCapsule.GetStart();
        mDamageSpheres[1].mRadius = mColliCapsule.GetRadius();
        mDamageSpheres[1].mPosition = mColliCapsule.GetEnd();
    }
}

void Em403WarLion::SelectAction() {
    if (mStartAngerEnd != 0) {
        StartAngerEnd();
        mStartAngerEnd = 0;
    } else if (mStartRoomLight != 0) {
        StartRoomLight();
        mStartRoomLight = 0;
    } else if (mStartExplosion != 0) {
        StartExplosion();
        mStartExplosion = 0;
    } else if (mTarget != 0) {
        atn::Vector3 target = mTarget->GetPosition();
        atn::Vector3 difference = target - mPosition;
        float distance = difference.GetLength();
        if (mMoveState == MOVE_STATE_NORMAL) {
            if (mActionTimer > (IsAngry() ? 30 : 180)) {
                if (distance < 40.0f) {
                    if (IsAngry() && rand() % 50 < 30) {
                        mStartExplosion = 1;
                    }
                    bool isRush = false;
                    if (rand() % 50 < 10) {
                        atn::ColliResult entry;
                        atn::Vector3 start = mPosition;
                        start.y += 10.0f;
                        atn::Vector3 end = start + difference.GetNormalize() * 500.0f;
                        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                            entry.mContact -= difference.GetNormalize() * mColliSphere.mRadius;
                            if ((entry.mContact - start).GetLength() > 80.0f) {
                                mMoveGoal = entry.mContact;
                                mMoveGoal.y = mPosition.y;
                                mGoalRotation.Set(0.0f, atn::GetRotationFromDirection(difference).y, 0.0f);
                                StartRush();
                                isRush = true;
                            }
                        }
                    }
                    if (!isRush) {
                        StartNormalAttack(0);
                    }
                } else if (IsAngry()) {
                    if (rand() % 3 != 0) {
                        atn::ColliResult entry;
                        atn::Vector3 start = mPosition;
                        start.y += 10.0f;
                        atn::Vector3 end = start + difference.GetNormalize() * 500.0f;
                        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                            entry.mContact -= difference.GetNormalize() * mColliSphere.mRadius;
                            if ((entry.mContact - start).GetLength() > 60.0f) {
                                mMoveGoal = entry.mContact;
                                mMoveGoal.y = mPosition.y;
                                mGoalRotation.Set(0.0f, atn::GetRotationFromDirection(difference).y, 0.0f);
                                StartRush();
                            }
                        }
                    } else {
                        StartExplosion();
                    }
                } else {
                    atn::Vector3 escapePosition;
                    float escapeRotation;
                    FindSidePosition(&escapePosition, &escapeRotation, target, mTarget->GetRotation().y, 20.0f);
                    mEscapePosition = escapePosition;
                    mEscapeRotation.Set(0.0f, escapeRotation, 0.0f);
                    StartEscape();
                }
            }
        } else if (mMoveState == MOVE_STATE_JUMPS) {
            if (mJumpNotified == 0) {
                mJumpNotified = 1;
                GameTask::Order()->SetLocalFlag(90, 3);
            }
            if (mJumpCount <= 0) {
                mMoveState = MOVE_STATE_NORMAL;
                mMoveGoal = GetNextPoint(mJumpPointId, &mJumpPointId);
                mGoalRotation = atn::GetRotationFromDirection(mMoveGoal - mPosition);
                StartJumpEnd();
            } else {
                mJumpCount--;
                MakePath(&mJumpCurve, mJumpPointId, &mJumpPointId);
                if (mJumpCount % 3 == 0) {
                    mAttackHitId = BattleTask::Order()->GetHitId();
                }
                StartJump();
            }
        } else if (mMoveState == MOVE_STATE_JUMP_END) {
            mMoveState = MOVE_STATE_LOOKS_FOR_VICTIM;
            mMoveGoal = GetNextPoint(mJumpPointId, &mJumpPointId);
            mGoalRotation = atn::GetRotationFromDirection(mMoveGoal - mPosition);
            StartJumpEnd();
        } else if (mMoveState == MOVE_STATE_LOOKS_FOR_VICTIM) {
            float angle = atn::NormalizeDegree(
                atn::RadToDeg(atn::GetRotationFromDirection(difference.GetNormalize()).y - GetRotation().y));
            if (atn::Abs(angle) <= 60.0f && distance < 200.0f) {
                atn::Vector3 start = mPosition;
                start.y += 10.0f;
                atn::Vector3 end = target;
                end.y += 10.0f;
                if (atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end, atn::ColliList::QUERY_NO_CHARA,
                                                                          &mColliCapsule,
                                                                          0) == 0) {
                    mMoveState = MOVE_STATE_CATCHES;
                    StartLeap();
                }
            }
        } else if (mMoveState == MOVE_STATE_CATCHES) {
            mMoveState = MOVE_STATE_NORMAL;
            mHoldChara = 0;
        }
    }
}

// Finds the ground below the position. Inlined in Em403WarLion::UpdateAngerEnd and UpdateRoomLight,
// the name is descriptive.
int Em403WarLion::FindGround(atn::ColliResult* entry, const atn::Vector3& position) {
    atn::Vector3 down(0.0f, -100.0f, 0.0f);
    return atn::ColliList::instance_->FindSegmentHit(entry, position, down + position, atn::ColliList::QUERY_NO_CHARA,
                                                     &mColliCapsule, 0);
}

void Em403WarLion::StartNormalAttack(int fast) {
    ResetAction(ACTION_MODE_NORMAL_ATTACK);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_ATS00, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, fast != 0 ? 2.0f : 1.0f);
}

void Em403WarLion::StartAngerEnd() {
    ResetAction(ACTION_MODE_ANGER_END);
    SetMotion(MOTION_ID::CH_SK01A, 0.0f, 0, 0);
    PlayDiveEffect();
    mStartExplosion = 0;
}

void Em403WarLion::StartRoomLight() {
    ResetAction(ACTION_MODE_ROOM_LIGHT);
    SetMotion(MOTION_ID::CH_SK01A, 0.0f, 0, 0);
    PlayDiveEffect();
}

void Em403WarLion::StartExplosion() {
    ResetAction(ACTION_MODE_EXPLOSION);
    SetMotion(MOTION_ID::CH_SK05A, 0.0f, 0, 0);
}

void Em403WarLion::StartEscape() {
    ResetAction(ACTION_MODE_ESCAPE);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.5f);
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    PlayDiveEffect();
}

void Em403WarLion::StartJump() {
    ResetAction(ACTION_MODE_JUMP);
    SetMotion(MOTION_ID::CH_SK02A, 0.0f, 0, 1);
    mRotation = atn::GetRotationFromDirection(mJumpCurve.GetPosition(1.0f / 27.0f) - mJumpCurve.GetPosition(0.0f));
}

void Em403WarLion::StartJumpEnd() {
    ResetAction(ACTION_MODE_JUMP_END);
    SetMotion(MOTION_ID::CH_SK02B, 0.0f, 0, 1);
    mRotation = mGoalRotation;
    mMoveVector = mMoveGoal - mPosition;
    mMoveVector *= 1.0f / mModel.GetMotionEndFrame(0);
}

void Em403WarLion::StartRush() {
    ResetAction(ACTION_MODE_RUSH);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.5f);
}

void Em403WarLion::StartLeap() {
    ResetAction(ACTION_MODE_LEAP);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.5f);
    mLeapStart = mPosition;
    mLeapEnd = mTarget->GetPosition();
    atn::Vector3 direction = mLeapEnd - mPosition;
    direction.y = 0.0f;
    mLeapEnd -= direction.GetNormalize() * 10.0f;
    mRotation = atn::GetRotationFromDirection(direction.GetNormalize());
    GameTask::instance_->SetLocalFlag(93, 2);
    mHoldChara = mTarget;
    if (mHoldChara != 0) {
        mHoldChara->SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlMatHoldPre(mHoldChara, this));
    }
}

void Em403WarLion::UpdateWait() {
    if (mMoveState == MOVE_STATE_LOOKS_FOR_VICTIM &&
        (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE)) {
        MoveToChara(mTarget, -1.0f, 0);
    }
    UpdateMove();
}

void Em403WarLion::UpdateStop() {
    if (mActionTimer > 60) {
        ResetAction(ACTION_MODE_WAIT);
        return;
    }
    TurnAndMove(0.0f, mRotation, 0.0f, 0);
}

void Em403WarLion::UpdateNormalAttack() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ResetAction(ACTION_MODE_WAIT);
        return;
    }
    if (mModel.GetMotionFrame(0) < 20.0f) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        float angle = atn::NormalizeDegree(
            atn::RadToDeg(atn::GetRotationFromDirection(direction.GetNormalize()).y - mRotation.y));
        // BUG: the limit is in radians, the angle in degrees.
        float absAngle = atn::Abs(angle);
        if (absAngle > atn::math::DegreeToRadian(2.0f)) {
            angle = angle / absAngle * atn::math::DegreeToRadian(2.0f);
        }
        mRotation.y += angle;
    }
    if (mModel.GetMotionFrame(0) >= 19.0f && mModel.GetMotionFrame(0) <= 26.0f) {
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_WAR_LION_ATTACK), mHitId, 0.0f, 30, -1);
    }
}

void Em403WarLion::UpdateAngerEnd() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 6.0f) {
            mActionState = 1;
            SetMotion(MOTION_ID::CH_SK01B, 1.0f, 0, 0);
            atn::ColliResult entry;
            atn::Vector3 position(-18.0f, 30.0f, 600.0f);
            const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(610);
            if (point != 0) {
                position = point->mPosition;
            }
            mPosition = position;
            if (FindGround(&entry, position)) {
                mPosition = entry.mPosition;
            }
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 2;
            SetMotion(MOTION_ID::CH_SK04A, 0.0f, 0, 0);
        } else if (mModel.GetMotionFrame(0) <= 10.0f) {
            CalcBaseMatrix();
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_WAR_LION_LANDING);
            BattleTask::instance_->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        }
    } else {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            GameTask::instance_->SetLocalFlag(205, 1);
            ResetAction(ACTION_MODE_WAIT);
        }
    }
}

void Em403WarLion::UpdateRoomLight() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 6.0f) {
            mActionState = 1;
            SetMotion(MOTION_ID::CH_SK01B, 1.0f, 0, 0);
            atn::ColliResult entry;
            atn::Vector3 position(-18.0f, 30.0f, 600.0f);
            const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(610);
            if (point != 0) {
                position = point->mPosition;
            }
            mPosition = position;
            if (FindGround(&entry, position)) {
                mPosition = entry.mPosition;
            }
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionState = 2;
            SetMotion(MOTION_ID::CH_SK05A, 0.0f, 0, 0);
        } else if (mModel.GetMotionFrame(0) <= 10.0f) {
            CalcBaseMatrix();
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_WAR_LION_LANDING);
            BattleTask::instance_->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        }
    } else {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ResetAction(ACTION_MODE_WAIT);
        } else if (45.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 47.0f &&
                   GameTask::instance_->GetLocalFlag(92) < 1) {
            GameTask::instance_->SetLocalFlag(92, 1);
            SkillEffectManager::instance_->FinishAll(0);
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                if (gimmick->GetKind() == GimmickCommon::KIND_ROOM_LIGHT && gimmick->GetNo() == 1) {
                    gmk::ScriptParam param(2);
                    gimmick->ScriptTrigger(&param);
                    break;
                }
            }
        }
    }
}

void Em403WarLion::UpdateExplosion() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 40.0f) {
            mActionState = 1;
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_WAR_LION_PRESS);
            BattleTask::instance_->Explode(this, skill, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
            GameTask::instance_->SetShake(10, 4.0f, 10.0f);
        }
    } else if (mActionState == 1) {
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            ResetAction(ACTION_MODE_WAIT);
        }
    }
}

void Em403WarLion::UpdateEscape() {
    if (mModel.GetMotionFrame(0) >= 6.0f) {
        if (mEscapeNotified == 0) {
            mEscapeNotified = 1;
            GameTask::instance_->SetLocalFlag(90, 1);
        }
        ResetAction(ACTION_MODE_ESCAPE_END);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01B, 1.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 2.0f);
        atn::ColliResult entry;
        mPosition = mEscapePosition;
        atn::Vector3 down(0.0f, -100.0f, 0.0f);
        if (atn::ColliList::instance_->FindSegmentHit(&entry, mEscapePosition, down + mEscapePosition,
                                                      atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0)) {
            mPosition = entry.mPosition;
        }
        mRotation = mEscapeRotation;
        atn::EffectManager::instance_->GroupClear(this, 101, 1);
    }
}

void Em403WarLion::UpdateEscapeEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mMoveState == MOVE_STATE_JUMPS) {
            ResetAction(ACTION_MODE_WAIT);
        } else {
            StartNormalAttack(1);
        }
    }
}

void Em403WarLion::UpdateJump() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ResetAction(ACTION_MODE_WAIT);
        return;
    }
    mPosition = mJumpCurve.GetPosition(1.0f / 27.0f * mActionTimer);
    atn::Vector3 previous = mJumpCurve.GetPosition(1.0f / 27.0f * (mActionTimer - 1));
    mRotation = atn::GetRotationFromDirection(mPosition - previous);
    if (mModel.GetMotionFrame(0) >= 5.0f && mModel.GetMotionFrame(0) <= 25.0f) {
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_WAR_LION_CHARGE), mAttackHitId, 0.0f, 30,
                                      -1);
    }
}

void Em403WarLion::UpdateJumpEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ResetAction(ACTION_MODE_WAIT);
        return;
    }
    mPosition += mMoveVector;
    if (mModel.GetMotionFrame(0) >= 5.0f && mModel.GetMotionFrame(0) <= 25.0f) {
        CalcBaseMatrix();
        BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_WAR_LION_CHARGE), mHitId, 0.0f, 30, -1);
    }
}

void Em403WarLion::UpdateRush() {
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) >= 20.0f) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.5f);
            mModel.SetMotion(0, MOTION_ID::CH_RNN00, 0.0f, 1, 1, 0.1f, 1);
            mRotation = mGoalRotation;
            mMoveVector = (mMoveGoal - mPosition).GetNormalize() * 100.0f;
            mMoveVector *= 1.0f / mModel.GetMotionEndFrame(0);
            mActionState = 1;
        } else {
            float angle = atn::NormalizeAngle(mGoalRotation.y - mRotation.y);
            angle *= 0.1f;
            mRotation.y += angle;
        }
        return;
    }
    if ((mPosition - mMoveGoal).GetLength() < 10.0f) {
        ResetAction(ACTION_MODE_WAIT);
        return;
    }
    mPosition += mMoveVector;
    CalcBaseMatrix();
    const db::Skill* skill = db::GetSkill(db::SKILL_ID_WAR_LION_CHARGE);
    BattleTask::instance_->Attack(this, skill, mHitId, 0.0f, 30, -1);
    atn::Vector3 hit;
    atn::Vector3 start = mPosition;
    start.y += 15.0f;
    atn::Vector3 end = mPosition;
    end.y -= 15.0f;
    if (atn::ColliList::instance_->FindSegmentHitPosition(&hit, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mPosition.y = hit.y;
    }
}

void Em403WarLion::UpdateLeap() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        if (mHoldChara != 0) {
            mHoldChara->StartMatHold(&mHoldMatrix);
            StartHold();
        } else {
            ResetAction(ACTION_MODE_WAIT);
        }
        return;
    }
    float end = mModel.GetMotionEndFrame(0) - 6.0f;
    if (mModel.GetMotionFrame(0) <= end) {
        float rate = MAX(0.0f, MIN(1.0f, (mModel.GetMotionFrame(0) - 22.0f) / (end - 22.0f)));
        mPosition = atn::Lerp(mLeapStart, mLeapEnd, rate);
        return;
    }
    if (mActionState == 0) {
        mActionState = 1;
        return;
    }
    mModel.SetMotionSpeed(0, 1.0f);
    if (mHoldChara != 0 && mHoldChara->GetCtrlMode() == CONTROL_MODE_PROGRAM) {
        if (mHoldChara->GetCtrlModeSub() == CTRL_SUB_MAT_HOLD_GUARD) {
            if (mModel.GetMotionFrame(0) < 50.0f) {
                mModel.SetMotionSpeed(0, 0.02f);
            }
        } else if (mHoldChara->GetCtrlModeSub() == CTRL_SUB_GUARD_COUNTER) {
            StartHoldEnd(0.7f);
            mHoldChara = 0;
        }
    }
}

void Em403WarLion::UpdateHold() {
    if (mHoldChara == 0 || mHoldChara->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
        mHoldChara->GetCtrlModeSub() != CTRL_SUB_MAT_HOLD) {
        // BUG: mHoldChara may be 0 here.
        bool isDamaged = mHoldChara->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                         mHoldChara->GetCtrlModeSub() == CTRL_SUB_GUARD_COUNTER;
        StartHoldEnd(isDamaged ? 0.7f : 1.0f);
        if (mHoldChara->IsLiving() && !isDamaged) {
            mHoldChara->StartMatHoldRelease();
        }
        mHoldChara = 0;
    } else if (mHoldChara->GetModel()->GetMotionNo(0) == MOTION_ID::CH_IOA07B && mActionTimer > 90) {
        ResetAction(ACTION_MODE_HOLD_DAMAGE);
        SetMotion(MOTION_ID::CH_SK03C, 0.0f, 0, 0);
        mHoldChara->StartMatHoldDamage();
        mHoldChara = 0;
    } else if (mHoldNotified == 0 && mActionTimer == 10) {
        if (GameTask::instance_->GetLocalFlag(91) < 1) {
            GameTask::instance_->SetLocalFlag(91, 1);
        }
        mHoldNotified = 1;
    }
}

void Em403WarLion::UpdateHoldDamage() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ResetAction(ACTION_MODE_WAIT);
    }
}

void Em403WarLion::UpdateHoldEnd() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        ResetAction(ACTION_MODE_WAIT);
    }
}

void Em403WarLion::UpdateDizzy() {
    if (mDizzyHitCount > 5 || mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mAngryTimer = 450;
        mMoveState = MOVE_STATE_NORMAL;
        mStartExplosion = 1;
        mAngryHitCount = 0;
        BattleTask::instance_->StopPiyoEfp(&mModel);
        ResetAction(ACTION_MODE_WAIT);
    }
}

void Em403WarLion::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        StopModelEfp(1);
        mDeadDone = 1;
        NotifyDefeat();
        return;
    }
    mDeadTime = 0;
}

bool Em403WarLion::FindEscapePosition(int* count, atn::Vector3* position, float* rotationY) {
    (*count)++;
    if (*count > 5) {
        return true;
    }
    bool isAttacked = false;
    float attackRotation = 0.0f;
    float length = 40.0f;
    atn::Vector3 attackPosition(0.0f, 0.0f, 0.0f);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!player->IsRunning() || !player->IsAttackingFrame()) {
            continue;
        }
        if (player->GetCtrlModeSub() == CTRL_SUB_ATTACK || player->GetCtrlModeSub() == CTRL_SUB_ATTACK_NEXT) {
            if (BattleTask::instance_->FindAttackHitSphere(player, this, player->GetSkill(), -1, 0.0f) >= 0) {
                attackPosition = player->GetPosition();
                attackRotation = player->GetRotation().y;
                length = 15.0f;
                isAttacked = true;
                break;
            }
        } else if (player->GetCtrlModeSub() == CTRL_SUB_MAGIC) {
            if (player->GetSkill() != 0 && player->GetSkill()->mType == db::Skill::TYPE_MAGIC) {
                atn::Vector3 direction = player->GetControlDirection().GetNormalize();
                atn::Vector3 start = player->GetPosition();
                start.y += 20.0f;
                atn::Vector3 end = start + direction * 1000.0f;
                atn::ColliResult entry;
                if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, 0, player->GetColliCapsule(), 0) &&
                    (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA &&
                    entry.mOwner->GetOwner() == this) {
                    attackPosition = mPosition;
                    attackRotation = atn::GetRotationFromDirection(direction).y;
                    length = 40.0f;
                    isAttacked = true;
                    break;
                }
            }
        } else if (player->GetCtrlModeSub() == CTRL_SUB_CHARGE_ATTACK) {
            atn::Vector3 goal = player->GetControlDirection();
            if (BattleTask::instance_->FindExplodeHitSphere(player, this, player->mSkill, -1, goal, 1, -1) >= 0) {
                attackPosition = goal;
                attackRotation = player->GetRotation().y;
                isAttacked = true;
                break;
            }
        } else {
            attackPosition = player->GetPosition();
            attackRotation = player->GetRotation().y;
            isAttacked = true;
            break;
        }
    }
    if (isAttacked) {
        FindSidePosition(position, rotationY, attackPosition, attackRotation, length);
        return true;
    }
    return false;
}

void Em403WarLion::FindSidePosition(atn::Vector3* position, float* rotationY, const atn::Vector3& center,
                                      float angle, float length) {
    atn::ColliResult entry;
    atn::Vector3 move(0.0f, 0.0f, length);
    atn::Vector3 start = center;
    start.y += mColliSphere.mRadius;
    atn::Vector3 farthest;
    float maxSquareDistance = 0.0f;
    float farthestRotation = mRotation.y;
    for (int i = 0; i < 2; i++) {
        float side = (float)M_PI * i + angle - (float)M_PI / 2;
        atn::Vector3 end = atn::RotMatrixY(side) * move;
        atn::ColliList::instance_->FindSphereHit(&entry, start, end, mColliSphere.mRadius,
                                                 atn::ColliList::QUERY_NO_CHARA, &mColliCapsule, 0);
        end = entry.mPosition;
        float squareDistance = (end - start).GetSquareLength();
        if (squareDistance > maxSquareDistance) {
            farthestRotation = atn::NormalizeAngle((float)M_PI + side);
            maxSquareDistance = squareDistance;
            farthest = end;
        }
    }
    *position = farthest;
    *rotationY = farthestRotation;
}

atn::Vector3 Em403WarLion::FindFarPoint(int* id, int isSecondSide, int isFirstSide) {
    atn::Vector3 result = atn::constant::VEC3_ZERO;
    atn::Vector3 center = atn::constant::VEC3_ZERO;
    int count = 1;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsRunning()) {
            count++;
            center += player->GetPosition();
        }
    }
    float rate = 1.0f / count;
    center *= rate;
    int farthestId = 0;
    float maxSquareDistance = 0.0f;
    for (int i = 0; i < 10; i++) {
        const JumpPoint& jump = sJumpPoints[i];
        if (jump.mSecondSide == isSecondSide && jump.mFirstSide == isFirstSide) {
            const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(jump.mId);
            if (point != 0) {
                float squareDistance = (point->mPosition - center).GetSquareLength();
                if (squareDistance > maxSquareDistance) {
                    maxSquareDistance = squareDistance;
                    result = point->mPosition;
                    farthestId = point->mId;
                }
            }
        }
    }
    if (id != 0) {
        *id = farthestId;
    }
    return result;
}

atn::Vector3 Em403WarLion::GetNextPoint(int id, int* nextId) {
    atn::Vector3 result = atn::constant::VEC3_ZERO;
    int next = 0;
    for (int i = 0; i < 10; i++) {
        if (id == sJumpPoints[i].mId) {
            next = i == 9 ? sJumpPoints[0].mId : sJumpPoints[i + 1].mId;
        }
    }
    const gs::WarpPoint* point = GameTask::instance_->GetCurrentScene()->FindPoint(next);
    if (point != 0) {
        result = point->mPosition;
    }
    if (nextId != 0) {
        *nextId = next;
    }
    return result;
}

bool Em403WarLion::MakePath(atn::NaturalCubicCurve* path, int id, int* lastId) {
    int last = 0;
    int middle = 0;
    atn::Vector3 middlePosition = atn::constant::VEC3_ZERO;
    atn::Vector3 lastPosition = atn::constant::VEC3_ZERO;
    atn::Vector3 startPosition = atn::constant::VEC3_ZERO;
    for (int i = 0; i < 10; i++) {
        if (id == sJumpPoints[i].mId) {
            int next = i + 1;
            if (next == 10) {
                next = 0;
            }
            middle = sJumpPoints[next].mId;
            int second = next + 1;
            if (second == 10) {
                second = 0;
            }
            last = sJumpPoints[second].mId;
            break;
        }
    }
    const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(id);
    if (point != 0) {
        startPosition = point->mPosition;
    }
    point = GameTask::Order()->GetCurrentScene()->FindPoint(middle);
    if (point != 0) {
        middlePosition = point->mPosition;
    }
    point = GameTask::Order()->GetCurrentScene()->FindPoint(last);
    if (point != 0) {
        lastPosition = point->mPosition;
    }
    std::vector<atn::Vector3> points;
    points.push_back(startPosition);
    points.push_back(middlePosition);
    points.push_back(lastPosition);
    path->Create(points);
    if (lastId != 0) {
        *lastId = last;
    }
    return true;
}

bool Em403WarLion::AdjustJumpCount(int* count, int id) {
    int index;
    for (index = 0; index < 10; index++) {
        if (id == sJumpPoints[index].mId) {
            break;
        }
    }
    int last = (index + *count * 2) % 10;
    while (sJumpPoints[last].mFirstSide == 0) {
        (*count)++;
        last = (index + *count * 2) % 10;
    }
    return true;
}

bool Em403WarLion::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_LEAP && mModel.GetMotionFrame(0) < 42.0f) {
        return true;
    }
    return false;
}

