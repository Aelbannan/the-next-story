#include "Em202SpiderBase.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

const atn::Color gGuardOffColor(0.7f, 0.2f, 0.2f, 1.0f);

inline int Em202SpiderBase::GetNeedleWaitFrame() const {
    return mNeedle != 0 ? mNeedle->mEffect.mInterval : 90;
}

inline int Em202SpiderBase::GetTackleWaitFrame() const {
    return mTackle != 0 ? mTackle->mEffect.mInterval : 60;
}

inline float Em202SpiderBase::GetTackleDistance() const {
    float distance = 30.0f;
    if (mTackle != 0) {
        distance = mTackle->mEffect.mRange;
    }
    return distance;
}

inline void Em202SpiderBase::ResetAction() {
    mActionTimer = 0;
    mActionState = 0;
    mNeedleTimer = GetNeedleWaitFrame();
    mHitId = BattleTask::instance_->GetHitId();
    mNeedleChargeSound.Stop(15, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

inline void Em202SpiderBase::StartWait() {
    ResetAction();
    mActionMode = ACTION_MODE_WAIT;
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em202SpiderBase::StartApproach() {
    ResetAction();
    mActionMode = ACTION_MODE_APPROACH;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    mLastActionTarget = mTarget;
}

inline void Em202SpiderBase::StartKeepDistance() {
    ResetAction();
    mActionMode = ACTION_MODE_KEEP_DISTANCE;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    mTimer = GetTackleWaitFrame();
    mLastActionTarget = mTarget;
}

inline void Em202SpiderBase::StartStun() {
    ResetAction();
    mActionMode = ACTION_MODE_STUN;
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
    atn::eff::nbEffGroup(this, 200);
    atn::EffectManager::instance_->PlayEfp(mSc00301bEfp, &mModel, 1.0f);
    BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
}

inline void Em202SpiderBase::StartJump(const atn::Vector3& position, const atn::Vector3& offset) {
    ResetAction();
    mActionMode = ACTION_MODE_JUMP;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00C, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 target = position + offset;
    mAppearJumpTime = mModel.GetMotionEndFrame(0);
    mAppearSpeed = (target - mPosition) / mAppearJumpTime;
    float gravity = -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    mAppearSpeed.y -= 0.5f * (mAppearJumpTime * gravity);
    mTimer = 0;
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
}

inline void Em202SpiderBase::UpdateJump() {
    mTimer++;
    if (mTimer >= mAppearJumpTime) {
        StartWait();
        mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    } else {
        atn::Vector3 prevPosition(mPosition);  // not used
        mPosition += mAppearSpeed;
        mAppearSpeed.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    }
}

Em202SpiderBase::Em202SpiderBase(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionTimer(0), mUnk14B4(0), mNeedleChargeTime(60), mNeedleChargeTime2(15),
      mNeedleDist(70.0f), mNeedleTheta(180.0f), mAttackDist(30.0f), mGuardTheta(PI), mTurnProgress(0),
      mTurnStartRotation(0.0f), mTurnEndRotation(0.0f), mDamagedCount(0), mEnableActions(0), mTarget(0),
      mLastActionTarget(0), mActionState(0), mTimer(90), mNeedleTimer(90), mAppearJumpTime(0), mUnk15A0(1.0f),
      mBodyColor(1.0f, 1.0f, 1.0f, 1.0f), mDebugDisp(0) {
    Event::String path("database/chara/special/");
    Event::String name("db_em202_base_00.csv");
    atn::Csv csv(point->mUserData, strlen(point->mUserData));
    do {
        const char* cell = csv.GetNextCell();
        if (cell == 0 || strcmp(cell, "") == 0) {
            break;
        }
        if (strncmp(cell, "db_name=", 8) == 0) {
            name = cell + 8;
        }
    } while (csv.NextLine());
    Event::String fileName(path + name);
    mParamFile.LoadRequest(fileName.c_str());
    mMoveSpeed = 0.5f;
    mTackle = db::GetSkill(db::SKILL_ID_PALM_CRAB_CHARGE);
    mNeedle = db::GetSkill(db::SKILL_ID_PALM_CRAB_NEEDLE);
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSc00301bEfp.LoadRequest("/effect/ef_sc003_01b.efp");
}

Em202SpiderBase::~Em202SpiderBase() {}

bool Em202SpiderBase::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc001Efp.IsLoading() &&
        !mSk002dEfp.IsLoading() && !mUc007Efp.IsLoading() && !mParamFile.IsLoading()) {
        if (mParamFile.GetBuffer() != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentScene() != 0) {
            atn::Csv csv(mParamFile.GetBuffer(), mParamFile.GetSize());
            do {
                const char* cell = csv.GetNextCell();
                if (strcmp(cell, "NormalAttack") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_NORMAL_ATTACK;
                    }
                } else if (strcmp(cell, "Needle") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_NEEDLE;
                    }
                } else if (strcmp(cell, "Move") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_MOVE;
                    }
                } else if (strcmp(cell, "BasePoints") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* basePoint = GameTask::instance_->FindPoint(id);
                        if (basePoint != 0) {
                            mBasePoints.push_back(basePoint);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "NeedleChargeTime") == 0) {
                    mNeedleChargeTime = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleChargeTime2") == 0) {
                    mNeedleChargeTime2 = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackDist") == 0) {
                    mAttackDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleDist") == 0) {
                    mNeedleDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeCount") == 0) {
                    mEscapeCount = atoi(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeSpeed") == 0) {
                    mEscapeSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "GuardTheta") == 0) {
                    mGuardTheta = PI / 180.0f * atn::atof(csv.GetNextCell());
                    // BUG: the angle is in radians, so this never applies.
                    if (fabsf(mGuardTheta - 180.0f) < FLT_EPSILON) {
                        mGuardTheta = 179.0f;
                    }
                } else if (strcmp(cell, "NeedleTheta") == 0) {
                    mNeedleTheta = PI / 180.0f * atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackle = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleID") == 0) {
                    mNeedle = db::GetSkill(atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleChargeSE") == 0) {
                    sprintf(mNeedleChargeSE, "%s", csv.GetNextCell());
                } else if (strcmp(cell, "MoveSE") == 0) {
                    sprintf(mMoveSE, "%s", csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS | CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLOW | CharaStatus::COND_SLEEP | CharaStatus::COND_WEAK_SLOW |
                                    CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mMindows.CreateFolder("em308_ParmCrab")->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em202SpiderBase::Execute() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode == ACTION_MODE_TURN) {
        mTargetMode = TARGET_MODE_NONE;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    mAIData.mTarget = mTarget;
    mActionTimer++;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            UpdateMove();
        }
    } else {
        switch (mActionMode) {
            case ACTION_MODE_TACKLE: {
                if (IsAttackEnd()) {
                    mActionMode = ACTION_MODE_WAIT;
                    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTACK) {
                        SetControlMode(CONTROL_MODE_ACTION);
                    }
                }
                float frame = mModel.GetMotionFrame(0);
                if (frame >= 17.0f && frame <= 22.0f) {
                    CalcBaseMatrix();
                    int hitId = mHitId;
                    BattleTask::instance_->Attack(0, 0, this, db::GetSkill(db::SKILL_ID_SPIDER_CLAW), hitId, 0.0f, 30,
                                                  -1);
                }
                break;
            }
            case ACTION_MODE_NEEDLE:
                UpdateNeedle();
                break;
            case ACTION_MODE_DEAD:
                ControlDead();
                break;
            case ACTION_MODE_TURN:
                UpdateTurn();
                break;
            case ACTION_MODE_APPROACH:
                UpdateApproach();
                break;
            case ACTION_MODE_KEEP_DISTANCE:
                UpdateKeepDistance();
                break;
            case ACTION_MODE_ESCAPE:
                UpdateEscape();
                break;
            case ACTION_MODE_JUMP:
                if (mActionState == 0) {
                    UpdateJump();
                }
                break;
            case ACTION_MODE_GUARDED:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    StartWait();
                }
                break;
            case ACTION_MODE_STUN:
                if (mActionTimer >= 450) {
                    StartWait();
                }
                break;
            default:
                if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
                    mCtrlMode = CONTROL_MODE_ACTION;
                    MoveToChara(mTarget, -1.0f, 0);
                }
                UpdateMove();
                SelectAction();
                break;
        }
    }
    UpdateStatus();
    Update();
    atn::Vector3 start(mPosition);
    start.y -= 2.0f;
    if (mActionMode == ACTION_MODE_NEEDLE) {
        atn::Vector3 offset = GetDirection() * 10.0f;
        start += offset;
        mColliSphere.mRadius = mCollisionRadius;
        mColliSphere.mCenter = start;
        mColliSphere.mCenter.y += mColliSphere.mRadius;
    }
    atn::Vector3 end;
    end = start;
    end.y = mPosition.y + mCollisionRadius;
    mColliCapsule.Set(start, end, mCollisionRadius);
}

void Em202SpiderBase::Draw() {
    atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
    if (mStatus.IsDefenseDown()) {
        color = gGuardOffColor;
    }
    mBodyColor = Lerp(mBodyColor, color, 0.15f);
    mModel.FindMaterial("em202_body")->SetMatColor(atn::ToGXColor(mBodyColor));
    mModel.FindMaterial("em202_tail")->SetMatColor(atn::ToGXColor(mBodyColor));
    DrawRegister();
}

void Em202SpiderBase::Damaged(AttackInfo& info, int unused) {
    if (!mStatus.IsDefenseDown() && mActionMode != ACTION_MODE_GUARDED) {
        if (mActionMode == ACTION_MODE_NEEDLE) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
        if (info.mSkill->mType != db::Skill::TYPE_MAGIC && !(fabsf(mGuardTheta) < FLT_EPSILON)) {
            bool guard = false;
            float dot = (info.mHitPosition - mPosition).Dot(GetDirection());
            if (mActionMode == ACTION_MODE_NEEDLE) {
                if (dot < -(float)cos(mGuardTheta / 2.0f)) {
                    guard = true;
                }
            } else if (dot > (float)cos(mGuardTheta / 2.0f)) {
                guard = true;
            }
            if (guard) {
                info.mForce = atn::constant::VEC3_ZERO;
                info.mIsGuarded = 1;
            }
        }
        if (info.mIsGuarded == 0 && mActionMode == ACTION_MODE_NEEDLE && mActionState == 1) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
            mNeedleChargeSound.Stop(0, 0);
        }
    }
    if (mActionMode == ACTION_MODE_STUN) {
        info.mForce *= 0.0f;
    }
    float squareLength = info.mForce.GetSquareLength();
    if (!(fabsf(squareLength) < FLT_EPSILON) && squareLength >= 25.0f) {
        info.mForce.Normalize();
        info.mForce *= 4.9f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em202SpiderBase::DamagedSub(AttackInfo& info) {
    mDamagedCount++;
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_WAIT;
        ResetAction();
        mNeedleChargeSound.Stop(15, 0);
        atn::EffectManager::instance_->GroupClear(this, 200, 0);
    }
    if (IsDead()) {
        StartDeath();
    } else if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartStun();
    }
}

void Em202SpiderBase::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    StartJump(position, offset);
}

void Em202SpiderBase::StartGuarded(int noPush) {
    ResetAction();
    mActionMode = ACTION_MODE_GUARDED;
    SetControlMode(CONTROL_MODE_PROGRAM);
    mCtrlModeSub = CTRL_SUB_DAMAGE;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DMA12, 0.0f, 0, 0, 0.05f, 1);
}

void Em202SpiderBase::UpdateMove() {
    float distance = 0.0f;
    float rate = 1.0f;
    atn::Vector3 rotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move(mPointMove.GetMoveVector());
        distance = move.GetLength();
        if (distance > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        move.Normalize();
        atn::DirectionToRotation(move);
        mRotation.y = move.y;
        if (mActionMode == ACTION_MODE_ESCAPE) {
            rate *= mEscapeSpeed;
        }
        MoveWithoutTurn(distance, rotation, mMoveSpeed * rate);
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
    } else {
        rotation = mRotation;
        MoveWithTurn(distance, rotation, mMoveSpeed * rate, 0);
    }
}

void Em202SpiderBase::SelectAction() {
    mNeedleTimer--;
    if (mDamagedCount >= mEscapeCount && !mBasePoints.empty()) {
        StartEscape(mTarget);
    }
    if (mTarget != mLastActionTarget) {
        SetControlMode(CONTROL_MODE_ACTION);
        mNeedleTimer = GetNeedleWaitFrame();
        if (StartTurn(mTarget, ACTION_MODE_WAIT)) {
            return;
        }
    }
    atn::Vector3 difference = mTarget->GetPosition() - mPosition;
    float distance = difference.GetLengthXZ();
    if (mNeedleTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (distance <= mNeedleDist) {
            if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
                StartNeedle(mTarget);
            }
        } else {
            mNeedleTimer = GetNeedleWaitFrame();
        }
    } else {
        atn::Vector3 move(0.0f, -3.0f, 0.0f);
        if (atn::ColliList::instance_->FindSphereHitPosition(0, mPosition, move, 3.0f, atn::ColliList::QUERY_NO_CHARA,
                                                             0, 0)) {
            if (distance < GetTackleDistance()) {
                SetControlMode(CONTROL_MODE_ACTION);
                if (!StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE)) {
                    StartKeepDistance();
                }
            } else if (distance < mAttackDist) {
                SetControlMode(CONTROL_MODE_ACTION);
                if (!StartTurn(mTarget, ACTION_MODE_APPROACH)) {
                    StartApproach();
                }
            }
        }
    }
}

void Em202SpiderBase::UpdateNeedle() {
    switch (mActionState) {
        case 0:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mActionState = 1;
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mSk002dEfp, &mModel, 1.0f);
                mNeedleChargeSound = atn::SE::Play(mNeedleChargeSE, mPosition, 1.0f, 0, -1);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        case 1:
            mNeedleChargeFrame++;
            if (mNeedleChargeFrame >= mNeedleChargeTime) {
                mActionState = 2;
                mNeedleChargeFrame = 0;
                SetControlMode(CONTROL_MODE_PROGRAM);
                mCtrlModeSub = CTRL_SUB_ATTACK;
                atn::EffectManager::instance_->GroupClear(this, 0, 1);
                mNeedleChargeSound.Stop(15, 0);
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
            }
            break;
        case 2: {
            float frame = mModel.GetMotionFrame(0);
            if (12.5f < frame && frame < 13.5f) {
                mNeedleChargeFrame++;
                if (mNeedleChargeFrame < mNeedleChargeTime2) {
                    mModel.SetMotionFrame(0, 12.0f);
                }
            } else if (IsAttackEnd()) {
                StartWait();
            } else {
                frame = mModel.GetMotionFrame(0);
                if (frame >= 7.0f && frame < 8.0f) {
                    atn::Vector3 rotation = atn::GetRotationFromDirection(
                        mTarget->GetDamageSphere(0)->mPosition - mPosition);
                    // BUG: the limit is relative to mRotation.y, but is stored without it.
                    if (rotation.y - mRotation.y >= mNeedleTheta / 2.0f) {
                        rotation.y = mNeedleTheta / 2.0f;
                    } else if (rotation.y - mRotation.y <= -mNeedleTheta / 2.0f) {
                        rotation.y = -mNeedleTheta / 2.0f;
                    }
                    atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
                    atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
                    atn::Vector3 direction(0.0f, 0.0f, 3.0f);
                    direction.Transform(matrix);
                    if (mNeedle != 0) {
                        BattleTask::instance_->Throw(this, mNeedle, position, direction, 0, 0, 0, 0.0f, 1.0f);
                    }
                }
            }
            break;
        }
    }
}

void Em202SpiderBase::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        switch (mAfterTurnAction) {
            case ACTION_MODE_WAIT:
                StartWait();
                break;
            case ACTION_MODE_TACKLE:
                StartTackle(mTurnTarget);
                break;
            case ACTION_MODE_NEEDLE:
                // BUG: the other spiders call StartNeedle here.
                StartTackle(mTurnTarget);
                break;
            case ACTION_MODE_APPROACH:
                if (!StartTurn(mTurnTarget, ACTION_MODE_APPROACH)) {
                    StartApproach();
                }
                break;
            case ACTION_MODE_KEEP_DISTANCE:
                if (!StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE)) {
                    StartKeepDistance();
                }
                break;
            case ACTION_MODE_ESCAPE:
                StartEscape(mTarget);
                break;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mTurnProgress += 2;
        mRotation.y = atn::NormalizeAngle(
            mTurnStartRotation + mTurnProgress * atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation) / 12.0f);
    }
}

void Em202SpiderBase::UpdateApproach() {
    atn::Vector3 rotation;
    atn::Vector3 difference = mTarget->GetPosition() - mPosition;
    float distance = difference.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(difference);
    float tackleDistance = GetTackleDistance();
    if (mDamagedCount >= mEscapeCount && !mBasePoints.empty()) {
        StartEscape(mTarget);
    }
    if (distance < tackleDistance) {
        SetControlMode(CONTROL_MODE_ACTION);
        // The game makes the same call twice.
        if (!StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE) && !StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE)) {
            StartKeepDistance();
        }
    } else if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else {
        if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
            mCtrlMode = CONTROL_MODE_ACTION;
            MoveToChara(mTarget, -1.0f, 0);
        }
        UpdateMove();
    }
}

void Em202SpiderBase::UpdateKeepDistance() {
    float distance;
    float rate = 1.0f;
    atn::Vector3 rotation;
    atn::Vector3 difference = mTarget->GetPosition() - mPosition;
    distance = difference.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(difference);
    if (mDamagedCount >= mEscapeCount && !mBasePoints.empty()) {
        StartEscape(mTarget);
        return;
    }
    if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else if (distance > 0.8f * mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        // The game makes the same call twice.
        if (!StartTurn(mTarget, ACTION_MODE_APPROACH) && !StartTurn(mTarget, ACTION_MODE_APPROACH)) {
            StartApproach();
        }
    } else if (mTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_TACKLE)) {
            StartTackle(mTarget);
        }
    } else {
        float tackleDistance = GetTackleDistance();
        if (distance >= 0.8f * tackleDistance && distance <= 1.2f * tackleDistance) {
            mActionState = 1;
        } else if (distance < 0.8f * tackleDistance) {
            mActionState = 0;
        } else if (distance > 1.2f * tackleDistance) {
            mActionState = 2;
        }
        if (mActionState == 0) {
            distance = tackleDistance * (1.0f - distance / tackleDistance);
            rotation = distance <= 0.0f ? mRotation : atn::GetRotationFromDirection(difference.GetNormalize());
            rotation.y -= PI;
        } else if (mActionState == 1) {
            distance = 0.0f;
        } else if (mActionState == 2) {
            distance *= distance / tackleDistance;
        }
        mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
        MoveWithoutTurn(distance, rotation, mMoveSpeed * rate);
        mTimer--;
    }
}

void Em202SpiderBase::UpdateEscape() {
    atn::Vector3 rotation;
    atn::Vector3 difference = mEscapePosition - mPosition;
    float distance = difference.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(difference);
    if (distance < 20.0f) {
        SetControlMode(CONTROL_MODE_ACTION);
        mDamagedCount = 0;
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else {
        if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
            mCtrlMode = CONTROL_MODE_ACTION;
            MoveToWarpPoint(mEscapePoint->mId, 0);
        }
        UpdateMove();
    }
}

void Em202SpiderBase::ControlDead() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        mInactive = 1;
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (mDeadTime > 0) {
            mDeadTime--;
            if (mDeadTime == 29) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mUc001Efp, &mModel, 1.0f);
                StopModelEfp(1);
            }
        } else {
            mDeadDone = 1;
            Deactivate();
            NotifyDefeat();
        }
    } else {
        mDeadTime = 30;
    }
}

void Em202SpiderBase::StartTackle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NORMAL_ATTACK) != ENABLE_NORMAL_ATTACK) {
        if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else if (!StartTurn(target, ACTION_MODE_TACKLE)) {
        ResetAction();
        mActionMode = ACTION_MODE_TACKLE;
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position(target->GetPosition());
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em202SpiderBase::StartNeedle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NEEDLE) != ENABLE_NEEDLE) {
        if (!StartTurn(target, ACTION_MODE_WAIT)) {
            StartWait();
        }
    } else if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
        mActionMode = ACTION_MODE_NEEDLE;
        SetControlMode(CONTROL_MODE_ACTION);
        ResetAction();
        atn::Vector3 position(target->GetPosition());
        atn::Vector3 rotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.y = rotation.y;
        mRotation.z = 0.0f;
        mNeedleChargeFrame = 0;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    }
}

int Em202SpiderBase::StartTurn(CharaTask* target, int mode) {
    if (mActionMode == ACTION_MODE_TURN) {
        return 0;
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(target->GetPosition() - mPosition).y;
    float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
    if (-PI / 8.0f < angle && angle < PI / 8.0f) {
        return 0;
    }
    mTurnProgress = 0;
    mAfterTurnAction = mode;
    mTurnTarget = target;
    ResetAction();
    mActionMode = ACTION_MODE_TURN;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    return 1;
}

void Em202SpiderBase::StartDeath() {
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    mNeedleChargeSound.Stop(0, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
    ResetAction();
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    mActionMode = ACTION_MODE_DEAD;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    mPushVelocity = atn::constant::VEC3_ZERO;
    AddDefeatExp();
}

void Em202SpiderBase::StartEscape(CharaTask* target) {
    if (StartTurn(target, ACTION_MODE_ESCAPE)) {
        return;
    }
    ResetAction();
    mActionMode = ACTION_MODE_ESCAPE;
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    mLastActionTarget = mTarget;
    // Looks for the farthest point; those behind the spider count double.
    float maxDistance = 0.0f;
    int id = -1;
    mEscapePoint = 0;
    for (int i = 0; i < mBasePoints.size(); i++) {
        float distance = (mBasePoints[i]->mPosition - mPosition).GetLengthXZ();
        atn::Vector3 direction = mBasePoints[i]->mPosition - mPosition;
        float targetAngle = atn::GetRotationFromDirection(direction.GetNormalize()).y;
        float angle = atn::NormalizeAngle(targetAngle - mRotation.y);
        if (angle > PI / 2 || angle < -PI / 2) {
            distance *= 2.0f;
        }
        if (distance > maxDistance) {
            maxDistance = distance;
            id = mBasePoints[i]->mId;
            mEscapePosition = mBasePoints[i]->mPosition;
            mEscapePoint = mBasePoints[i];
        }
    }
    if (mEscapePoint != 0) {
        MoveToWarpPoint(id, CharaPointMove::FLAG_ANY_ROTATION);
    } else {
        StartWait();
    }
}
