#include "Em308ParmCrab.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "Config.h"
#include "Em202SpiderBase.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "atn/MathConstant.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Material.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/ColliAttrTable.h"
#include "db/Skill.h"
#include "Event/CommonData.h"
#include "gs/NpcSetPoint.h"

inline int Em308ParmCrab::GetWaitTime() const {
    return mNeedleSkill != 0 ? mNeedleSkill->mEffect.mInterval : 90;
}

inline void Em308ParmCrab::ResetAction() {
    mActionTimer = 0;
    mActionState = 0;
    mNeedleTimer = GetWaitTime();
    mHitId = BattleTask::instance_->GetHitId();
    mNeedleChargeSound.Stop(15, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
}

inline void Em308ParmCrab::ChangeActionMode(int mode) {
    ResetAction();
    mActionMode = mode;
}

inline void Em308ParmCrab::StartWait() {
    ChangeActionMode(ACTION_MODE_WAIT);
    SetControlMode(CONTROL_MODE_ACTION);
}

inline void Em308ParmCrab::StartApproach(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_APPROACH)) {
        ChangeActionMode(ACTION_MODE_APPROACH);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
    }
}

inline void Em308ParmCrab::StartKeepDistance(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_KEEP_DISTANCE)) {
        ChangeActionMode(ACTION_MODE_KEEP_DISTANCE);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mTimer = mTackleSkill != 0 ? mTackleSkill->mEffect.mInterval : 60;
    }
}

inline void Em308ParmCrab::UpdateJump() {
    if (mActionState == 0) {
        mTimer++;
        if (mTimer >= mAppearJumpTime) {
            StartWait();
            mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            atn::Vector3 prevPosition = mPosition;
            mPosition += mAppearSpeed;
            mAppearSpeed.y += -98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate);
        }
    }
}

// Cannot move for some time.
inline void Em308ParmCrab::StartFreeze() {
    ChangeActionMode(ACTION_MODE_FREEZE);
    SetControlMode(CONTROL_MODE_ACTION);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
    atn::eff::nbEffGroup(this, 200);
    atn::EffectManager::instance_->PlayEfp(mSc00301bEfp, &mModel, 1.0f);
    BattleTask::Order()->PopupCondition(GetCapsuleCenter(), CharaStatus::COND_PARALYSIS);
}

Em308ParmCrab::Em308ParmCrab(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionTimer(0), mUnk14B4(0), mNeedleChargeTime(60), mNeedleChargeTime2(15),
      mNeedleDist(70.0f), mNeedleTheta(180.0f), mAttackDist(30.0f), mGuardTheta(179.0f), mIsGuardReversed(0),
      mTurnProgress(0), mTurnStartRotation(0.0f), mTurnEndRotation(0.0f), mBuildUpTime(300), mRecoverInterval(45),
      mUnk1580(45), mRecoverRate(25.0f), mRecoverStartRate(50.0f), mRecoverEndRate(90.0f), mDamagedCount(0),
      mEscapeHpRate(0.5f), mEnableActions(0), mTarget(0), mUnk15C8(0), mActionState(0), mTimer(90), mNeedleTimer(90),
      mAppearJumpTime(0), mEffectCharaScale(1.0f), mBodyColor(1.0f, 1.0f, 1.0f, 1.0f), mDebugDisp(0) {
    Event::String path("database/chara/special/");
    Event::String name("db_em308_00_00.csv");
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
    mTackleSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_CHARGE);
    mNeedleSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_NEEDLE);
    mBuildUpSkill = db::GetSkill(db::SKILL_ID_PALM_CRAB_REGENERATION);
    mUc001Efp.LoadRequest("/effect/ef_uc001.efp");
    mSk002dEfp.LoadRequest("/effect/ef_sk002d.efp");
    mUc007Efp.LoadRequest("/effect/ef_uc007.efp");
    mSc00301bEfp.LoadRequest("/effect/ef_sc003_01b.efp");
}

Em308ParmCrab::~Em308ParmCrab() {}

bool Em308ParmCrab::Query() {
    if (!IsLoading() && (mGimmick == 0 || mGimmick->IsQueriedTask()) && !mUc001Efp.IsLoading() &&
        !mSk002dEfp.IsLoading() && !mUc007Efp.IsLoading() && !mSc00301bEfp.IsLoading() && !mParamFile.IsLoading()) {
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
                } else if (strcmp(cell, "Recover") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_RECOVER;
                    }
                } else if (strcmp(cell, "RecoverMove") == 0) {
                    if (strcmp(csv.GetNextCell(), "on") == 0) {
                        mEnableActions |= ENABLE_RECOVER_MOVE;
                    }
                } else if (strcmp(cell, "AutoLockon") == 0) {
                    if (strcmp(csv.GetNextCell(), "off") == 0) {
                        mNoDirectionTarget = 1;
                    }
                } else if (strcmp(cell, "BasePoints") == 0) {
                    int id;
                    do {
                        id = atn::atoi(csv.GetNextCell());
                        const gs::WarpPoint* point = GameTask::instance_->FindPoint(id);
                        if (point != 0) {
                            mBasePoints.push_back(point);
                        }
                    } while (id != 0);
                } else if (strcmp(cell, "NeedleChargeTime") == 0) {
                    mNeedleChargeTime = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleChargeTime2") == 0) {
                    mNeedleChargeTime2 = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "AttackDist") == 0) {
                    mAttackDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "NeedleDist") == 0) {
                    mNeedleDist = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeHpRate") == 0) {
                    mEscapeHpRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "EscapeSpeed") == 0) {
                    mEscapeSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "GuardTheta") == 0) {
                    mGuardTheta = atn::atof(csv.GetNextCell());
                    if (atn::Abs(mGuardTheta - 180.0f) < FLT_EPSILON) {
                        mGuardTheta = 179.0f;
                    }
                } else if (strcmp(cell, "NeedleTheta") == 0) {
                    mNeedleTheta = (float)M_PI / 180.0f * atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "BuildUpTime") == 0) {
                    mBuildUpTime = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "RecoverInterval") == 0) {
                    mUnk1580 = mRecoverInterval = ::atoi(csv.GetNextCell());
                } else if (strcmp(cell, "RecoverRate") == 0) {
                    mRecoverRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "RecoverStartRate") == 0) {
                    mRecoverStartRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "RecoverEndRate") == 0) {
                    mRecoverEndRate = atn::atof(csv.GetNextCell());
                } else if (strcmp(cell, "TackleID") == 0) {
                    mTackleSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleID") == 0) {
                    mNeedleSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "BuildUpSkillId") == 0) {
                    mBuildUpSkill = db::GetSkill(::atoi(csv.GetNextCell()));
                } else if (strcmp(cell, "NeedleChargeSE") == 0) {
                    sprintf(mNeedleChargeSE, "%s", csv.GetNextCell());
                } else if (strcmp(cell, "MoveSE") == 0) {
                    sprintf(mMoveSE, "%s", csv.GetNextCell());
                } else if (strcmp(cell, "EffectCharaScale") == 0) {
                    mEffectCharaScale = atn::atof(csv.GetNextCell());
                }
            } while (csv.NextLine());
        }
        mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_STONE | CharaStatus::COND_PARALYSIS |
                                    CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP | CharaStatus::COND_DIZZY;
        mStatus.mImmuneCondition |= CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
        mTimer += rand() % 60;
        mSkillEffectScale = mEffectCharaScale;
        atn::MindowsFolder* folder = mMindows.CreateFolder("em308_ParmCrab");
        folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
        if (mGimmick != 0) {
            mGimmick->SetTaskPause(0);
            mGimmick->FreezeTask();
        }
        return true;
    }
    return false;
}

void Em308ParmCrab::Execute() {
    mAIData.mPrevTarget = mAIData.mTarget;
    if (mActionMode == ACTION_MODE_TURN) {
        mTargetMode = TARGET_MODE_NONE;
    } else {
        mTargetMode = TARGET_MODE_AUTO;
        mTarget = mAIData.mTarget;
    }
    if (mTarget == 0) {
        mTarget = PlayerManager::instance_->GetCharaTop();
    }
    mAIData.mTarget = mTarget;
    mActionTimer++;
    mIsGuardReversed = 0;
    if (mAIData.mBattleMode == 0 || mTarget == 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (mActionMode == ACTION_MODE_DEAD) {
            ControlDead();
        } else {
            UpdateMove();
        }
    } else {
        switch (mActionMode) {
        case ACTION_MODE_TACKLE:
            if (IsAttackEnd()) {
                StartWait();
            } else if (mModel.GetMotionFrame(0) >= 12.0f && mModel.GetMotionFrame(0) <= 17.0f) {
                BattleTask::instance_->Attack(this, mTackleSkill, mHitId, 0.0f, 30, -1);
            }
            break;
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
            UpdateJump();
            break;
        case ACTION_MODE_FREEZE:
            if (mActionTimer >= 450) {
                StartWait();
            }
            break;
        default:
            if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
                mCtrlMode = CONTROL_MODE_ACTION;
                if (mActionMode == ACTION_MODE_ESCAPE) {
                    MoveToWarpPoint(mFleePoint->mId, CharaPointMove::FLAG_ANY_ROTATION);
                } else {
                    MoveToChara(mTarget, 30.0f < 0.8f * mAttackDist ? 30.0f : 0.8f * mAttackDist, 0);
                }
            }
            UpdateMove();
            SelectAction();
            break;
        }
    }
    bool isOverWater = false;
    if ((mEnableActions & ENABLE_RECOVER) == ENABLE_RECOVER && !IsDead()) {
        atn::Segment line;
        line.mStart = mPosition;
        line.mStart.y += 5.0f;
        line.mEnd = mPosition;
        line.mEnd.y -= 5.0f;
        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, line.mStart, line.mEnd, atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0) && entry.mAttribute != 0) {
            unsigned int attribute = entry.mAttribute->mId;
            if (attribute == COLLI_ATTR_WATER || attribute == COLLI_ATTR_MUDDY_WATER ||
                (attribute >= COLLI_ATTR_UNDERWATER && attribute <= COLLI_ATTR_WATER_WAIST)) {
                isOverWater = true;
            }
        }
        if (isOverWater) {
            Battle::ApplyResult result;
            if (mBuildUpSkill->mType >= db::Skill::TYPE_MAGIC_CIRCLE &&
                mBuildUpSkill->mType <= db::Skill::TYPE_SUPPORT_CIRCLE) {
                SkillEffectManager::instance_->Play(mBuildUpSkill, this, this, mPosition, mRotation, 1.0f);
            } else {
                ApplySkill(&result, mBuildUpSkill, &mStatus, &mStatus, 0, &Battle::gNullFactor);
            }
        }
    }
    UpdateStatus();
    Update();
}

void Em308ParmCrab::Draw() {
    if (mModel.FindMaterial("em202_body") != 0 && mModel.FindMaterial("em202_tail") != 0) {
        atn::Color color(1.0f, 1.0f, 1.0f, 1.0f);
        if (mStatus.IsDefenseDown()) {
            color = gGuardOffColor;
        }
        mBodyColor = Lerp(mBodyColor, color, 0.15f);
        mModel.FindMaterial("em202_body")->SetMatColor(atn::ToGXColor(mBodyColor));
        mModel.FindMaterial("em202_tail")->SetMatColor(atn::ToGXColor(mBodyColor));
    }
    DrawRegister();
}

void Em308ParmCrab::UpdateCollision() {
    atn::Vector3 position = mPosition;
    position.y -= 2.0f;
    atn::Vector3 offset(0.0f, 0.0f, 0.0f);
    if (mActionMode == ACTION_MODE_NEEDLE) {
        offset = GetDirection() * 10.0f;
    }
    position += offset;
    mColliSphere.mCenter = position;
    mColliSphere.mRadius = 0.7f * mCollisionRadius;
    mColliSphere.mCenter.y += 0.7f * mCollisionRadius;
    atn::Vector3 end = position;
    end.y = mPosition.y + 0.7f * mCollisionRadius;
    mColliCapsule.Set(position, end, mColliSphere.mRadius);
}

void Em308ParmCrab::Damaged(AttackInfo& info, int unused) {
    bool isHelpless = mStatus.IsDefenseDown();
    if (!isHelpless) {
        if (mActionMode == ACTION_MODE_NEEDLE) {
            info.mForce = atn::constant::VEC3_ZERO;
        }
        if (!(atn::Abs(mGuardTheta) < FLT_EPSILON) && info.mSkill->mId != db::SKILL_ID_THRUST_SPIDER) {
            atn::Vector3 direction = (info.mHitPosition - mPosition).GetNormalize();
            if (mIsGuardReversed != 0) {
                direction *= -1.0f;
            }
            if (info.mSkill->mType != db::Skill::TYPE_MAGIC) {
                float cosine = direction.Dot(GetDirection());
                if (cosine > (float)cos((float)M_PI / 180.0f * (mGuardTheta / 2.0f))) {
                    info.mIsGuarded = 1;
                    info.mForce = atn::constant::VEC3_ZERO;
                }
            }
        }
    }
    if (info.mIsGuarded == 0 && mActionMode == ACTION_MODE_NEEDLE && mActionState == 1) {
        atn::EffectManager::instance_->GroupClear(this, 0, 0);
        mNeedleChargeSound.Stop(0, 0);
    }
    if (mActionMode == ACTION_MODE_FREEZE) {
        info.mForce *= 0.0f;
    }
    ApplyDamage(info);
    DamagedSub(info);
}

void Em308ParmCrab::DamagedSub(AttackInfo& info) {
    mDamagedCount++;
    if (mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
        mActionMode = ACTION_MODE_WAIT;
        ResetAction();
        mNeedleChargeSound.Stop(15, 0);
        atn::EffectManager::instance_->GroupClear(this, 200, 0);
    }
    if (IsDead()) {
        StartDeath();
        return;
    }
    if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_SHADOW_STITCH) {
        StartFreeze();
    }
}

// Jumps from position by offset; the jump takes as long as the motion.
inline void Em308ParmCrab::StartJump(const atn::Vector3& position, const atn::Vector3& offset) {
    ChangeActionMode(ACTION_MODE_JUMP);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SKM00C, 0.0f, 0, 0, 0.1f, 1);
    atn::Vector3 end = position + offset;
    mAppearJumpTime = mModel.GetMotionEndFrame(0);
    mAppearSpeed = (end - mPosition) / (float)mAppearJumpTime;
    float gravity = -98.1f / (float)(Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    mAppearSpeed.y -= 0.5f * (mAppearJumpTime * gravity);
    mTimer = 0;
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
}

void Em308ParmCrab::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    StartJump(position, offset);
}

void Em308ParmCrab::UpdateMove() {
    float power = 0.0f;
    float speed = 1.0f;
    if (mStatus.CheckCondition(CharaStatus::COND_BETOBETO)) {
        speed *= 0.5f;
    }
    speed *= mStatus.GetMotionSpeedRate();
    atn::Vector3 rotation;
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        mPointMove.Update();
        atn::Vector3 move = mPointMove.GetMoveVector();
        power = move.GetLength();
        if (power > 0.0001f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
        move = mTarget->GetPosition() - mPosition;
        move.y = 0.0f;
        move.Normalize();
        atn::DirectionToRotation(move);
        mRotation.y = move.y;
        if (mActionMode == ACTION_MODE_ESCAPE) {
            speed *= mEscapeSpeed;
        }
        speed *= mStatus.GetMotionSpeedRate();
        MoveWithoutTurn(power, rotation, mMoveSpeed * speed);
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        UpdateProgramControl();
        return;
    }
    rotation = mRotation;
    MoveWithTurn(power, rotation, mMoveSpeed * speed, 0);
}

void Em308ParmCrab::SelectAction() {
    mNeedleTimer--;
    if (mBasePoints.size() != 0 && mStatus.mHP / mStatus.GetMaxHP() < mEscapeHpRate && mTarget != 0 &&
        !mTarget->GetAttractHate()) {
        StartEscape(mTarget);
    }
    if (mTarget != mAIData.mPrevTarget) {
        SetControlMode(CONTROL_MODE_ACTION);
        mNeedleTimer = GetWaitTime();
        if (StartTurn(mTarget, ACTION_MODE_WAIT)) {
            return;
        }
    }
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    float distance = diff.GetLengthXZ();
    if (mNeedleTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (distance <= mNeedleDist) {
            if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
                StartNeedle(mTarget);
            }
        } else {
            mNeedleTimer = GetWaitTime();
        }
    } else {
        atn::Vector3 move(0.0f, -3.0f, 0.0f);
        if (atn::ColliList::instance_->FindSphereHitPosition(0, mPosition, move, 3.0f, atn::ColliList::QUERY_NO_CHARA,
                                                             0, 0)) {
            float range = 30.0f;
            if (mTackleSkill != 0) {
                range = mTackleSkill->mEffect.mRange;
            }
            if (distance < range) {
                SetControlMode(CONTROL_MODE_ACTION);
                StartKeepDistance(mTarget);
            } else if (distance < mAttackDist) {
                SetControlMode(CONTROL_MODE_ACTION);
                StartApproach(mTarget);
            }
        }
    }
}

void Em308ParmCrab::UpdateNeedle() {
    switch (mActionState) {
    case 0:
        if (mModel.GetMotionFrame(0) >= 20.0f) {
            mIsGuardReversed = 1;
        }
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
        mIsGuardReversed = 1;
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
    case 2:
        if (IsAttackEnd()) {
            StartWait();
        } else if (12.5f < mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) < 13.5f) {
            mNeedleChargeFrame++;
            if (mNeedleChargeFrame < mNeedleChargeTime2) {
                mModel.SetMotionFrame(0, 12.0f);
            }
        } else if (mModel.GetMotionFrame(0) >= 7.0f && mModel.GetMotionFrame(0) < 8.0f) {
            atn::Vector3 rotation = atn::GetRotationFromDirection(mTarget->GetDamageSphere(0)->mPosition - mPosition);
            float angle = rotation.y - mRotation.y;
            // BUG: the limit is relative to mRotation.y, but is stored without it.
            if (angle >= mNeedleTheta / 2.0f) {
                rotation.y = mNeedleTheta / 2.0f;
            } else if (angle <= -mNeedleTheta / 2.0f) {
                rotation.y = -mNeedleTheta / 2.0f;
            }
            atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
            atn::Vector3 position = GetModel()->GetNodeMatrix("hips")->GetTranslation();
            atn::Vector3 direction(0.0f, 0.0f, 3.0f);
            direction.Transform(matrix);
            if (mNeedleSkill != 0) {
                BattleTask::instance_->Throw(this, mNeedleSkill, position, direction, 0, 0, 0, 0.0f, 1.0f);
            }
        }
        if (mModel.GetMotionFrame(0) < 15.0f) {
            mIsGuardReversed = 1;
        }
        break;
    }
}

void Em308ParmCrab::UpdateTurn() {
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        switch (mAfterTurnAction) {
        case ACTION_MODE_WAIT:
            StartWait();
            break;
        case ACTION_MODE_TACKLE:
            StartTackle(mTurnTarget);
            break;
        case ACTION_MODE_NEEDLE:
            StartNeedle(mTurnTarget);
            break;
        case ACTION_MODE_APPROACH:
            StartApproach(mTurnTarget);
            break;
        case ACTION_MODE_KEEP_DISTANCE:
            StartKeepDistance(mTarget);
            break;
        case ACTION_MODE_ESCAPE:
            StartEscape(mTarget);
            break;
        }
    } else if (5.0f <= mModel.GetMotionFrame(0) && mModel.GetMotionFrame(0) <= 16.0f) {
        mTurnProgress += 2;
        float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
        mRotation.y = atn::NormalizeAngle(mTurnStartRotation + mTurnProgress * angle / 12.0f);
    }
}

void Em308ParmCrab::UpdateApproach() {
    atn::Vector3 rotation;
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    float distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
    float range = 30.0f;
    if (mTackleSkill != 0) {
        range = mTackleSkill->mEffect.mRange;
    }
    if (mBasePoints.size() != 0 && mStatus.mHP / mStatus.GetMaxHP() < mEscapeHpRate && mTarget != 0 &&
        !mTarget->GetAttractHate()) {
        StartEscape(mTarget);
    }
    if (distance < range) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_KEEP_DISTANCE)) {
            StartKeepDistance(mTarget);
        }
    } else if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else {
        if (mCtrlMode < CONTROL_MODE_PROGRAM || mCtrlMode > CONTROL_MODE_POINT_MOVE) {
            mCtrlMode = CONTROL_MODE_ACTION;
            MoveToChara(mTarget, 30.0f < 0.8f * mAttackDist ? 30.0f : 0.8f * mAttackDist, 0);
        }
        UpdateMove();
    }
}

void Em308ParmCrab::UpdateKeepDistance() {
    float distance;
    float speed = 1.0f;
    atn::Vector3 rotation;
    atn::Vector3 diff = mTarget->GetPosition() - mPosition;
    distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
    if (mBasePoints.size() != 0 && mStatus.mHP / mStatus.GetMaxHP() < mEscapeHpRate && mTarget != 0 &&
        !mTarget->GetAttractHate()) {
        StartEscape(mTarget);
    }
    if (distance > mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
    } else if (distance > 0.8f * mAttackDist) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_APPROACH)) {
            StartApproach(mTarget);
        }
    } else if (mTimer < 0) {
        SetControlMode(CONTROL_MODE_ACTION);
        if (!StartTurn(mTarget, ACTION_MODE_TACKLE)) {
            StartTackle(mTarget);
        }
    } else {
        float range = 30.0f;
        if (mTackleSkill != 0) {
            range = mTackleSkill->mEffect.mRange;
        }
        if (distance >= 0.8f * range && distance <= 1.2f * range) {
            mActionState = 1;
        } else if (distance < 0.8f * range) {
            mActionState = 0;
        } else if (distance > 1.2f * range) {
            mActionState = 2;
        }
        if (mActionState == 0) {
            distance = range * (1.0f - distance / range);
            rotation = distance <= 0.0f ? mRotation : atn::GetRotationFromDirection(diff.GetNormalize());
            rotation.y -= (float)M_PI;
        } else if (mActionState == 1) {
            distance = 0.0f;
        } else if (mActionState == 2) {
            distance *= distance / range;
        }
        mRotation.y = atn::GetRotationFromDirection(mTarget->GetPosition() - mPosition).y;
        if (mStatus.CheckCondition(CharaStatus::COND_SLIP) ||
            mStatus.CheckCondition(CharaStatus::COND_BETOBETO)) {
            speed *= 0.5f;
        }
        speed *= mStatus.GetMotionSpeedRate();
        MoveWithoutTurn(distance, rotation, mMoveSpeed * speed);
        mTimer--;
    }
}

void Em308ParmCrab::UpdateEscape() {
    atn::Vector3 rotation;
    atn::Vector3 diff = mEscapePosition - mPosition;
    float distance = diff.GetLengthXZ();
    rotation = atn::GetRotationFromDirection(diff);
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

void Em308ParmCrab::ControlDead() {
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
        MoveWithTurn(0.0f, atn::GetRotationFromDirection(mPushVelocity), 1.0f, 0);
        mDeadTime = 30;
    }
}

void Em308ParmCrab::StartTackle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NORMAL_ATTACK) != ENABLE_NORMAL_ATTACK) {
        if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
            StartNeedle(mTarget);
        }
        return;
    }
    if (!StartTurn(target, ACTION_MODE_TACKLE)) {
        ChangeActionMode(ACTION_MODE_TACKLE);
        SetControlMode(CONTROL_MODE_PROGRAM);
        mCtrlModeSub = CTRL_SUB_ATTACK;
        mHitId = BattleTask::instance_->GetHitId();
        atn::Vector3 position = target->GetPosition();
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, GetConditionMotionSpeed());
        mModel.SetMotion(0, MOTION_ID::CH_SK03A, 0.0f, 0, 0, 0.1f, 1);
    }
}

void Em308ParmCrab::StartNeedle(CharaTask* target) {
    if ((mEnableActions & ENABLE_NEEDLE) != ENABLE_NEEDLE) {
        if (!StartTurn(target, ACTION_MODE_WAIT)) {
            StartWait();
        }
        return;
    }
    if (!StartTurn(target, ACTION_MODE_NEEDLE)) {
        mActionMode = ACTION_MODE_NEEDLE;
        SetControlMode(CONTROL_MODE_ACTION);
        ResetAction();
        atn::Vector3 position = target->GetPosition();
        mRotation = atn::GetRotationFromDirection((position - mPosition).GetNormalize());
        mRotation.x = 0.0f;
        mRotation.z = 0.0f;
        mNeedleChargeFrame = 0;
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    }
}

bool Em308ParmCrab::StartTurn(CharaTask* target, int nextMode) {
    if (mActionMode == ACTION_MODE_TURN) {
        return false;
    }
    mTurnStartRotation = mRotation.y;
    mTurnEndRotation = atn::GetRotationFromDirection(target->GetPosition() - mPosition).y;
    float angle = atn::NormalizeAngle(mTurnEndRotation - mTurnStartRotation);
    if (-(float)M_PI / 8.0f < angle && angle < (float)M_PI / 8.0f) {
        return false;
    }
    mTurnProgress = 0;
    mAfterTurnAction = nextMode;
    mTurnTarget = target;
    ChangeActionMode(ACTION_MODE_TURN);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 2.0f);
    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 0, 0.1f, 1);
    return true;
}

void Em308ParmCrab::StartDeath() {
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    mNeedleChargeSound.Stop(0, 0);
    atn::EffectManager::instance_->GroupClear(this, 200, 0);
    ClearConditionEffect();
    ClearBufferedSkills();
    ClearAiAction(0, 1, 1, 1);
    ClearChant();
    ChangeActionMode(ACTION_MODE_DEAD);
    SetControlMode(CONTROL_MODE_MOTION);
    mModel.ClearMotion(0, 0.0f);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    AddDefeatExp();
}

void Em308ParmCrab::StartEscape(CharaTask* target) {
    if (!StartTurn(target, ACTION_MODE_ESCAPE)) {
        ChangeActionMode(ACTION_MODE_ESCAPE);
        mModel.ClearMotion(0, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_WKN00, 0.0f, 1, 0, 0.1f, 1);
        mEscapePoint = 0;
        int id = -1;
        float maxDistance = 0.0f;
        for (unsigned int i = 0; i < mBasePoints.size(); i++) {
            float distance = (mBasePoints[i]->mPosition - mPosition).GetLengthXZ();
            atn::Vector3 direction = mBasePoints[i]->mPosition - mPosition;
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction.GetNormalize()).y - mRotation.y);
            if (angle > (float)M_PI / 2.0f || angle < -(float)M_PI / 2.0f) {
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
}

