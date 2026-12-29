#include "EnemyQuarkFirst.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "EnemyManager.h"
#include "EnemyQuarkSecond.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "chr/ControlAttack.h"
#include "chr/ControlDamage.h"
#include "db/Database.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

// Looks for a free place around the target.
inline bool EnemyQuarkFirst::FindWarpPosition() {
    atn::Vector3 position = mAIData.mTarget->GetPosition();
    for (int i = 0; i < 8; i++) {
        atn::Vector3 offset(0.0f, 0.0f, 12.0f);
        offset.Transform(atn::RotMatrix('y', (float)M_PI * ((i + 2) % 8) / 4.0f));
        mMoveEnd = position + offset;
        atn::Vector3 start = position;
        start.y += 3.0f;
        atn::Vector3 end = mMoveEnd;
        end.y += 3.0f;
        if (!IsWall(start, end)) {
            return true;
        }
    }
    return false;
}

inline void EnemyQuarkFirst::StartWarpEffect() {
    if (mActionMode == ACTION_MODE_WARP) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
    }
}

inline void EnemyQuarkFirst::EndWarpEffect() {
    if (mActionMode == ACTION_MODE_WARP) {
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
    }
}

inline void EnemyQuarkFirst::EndCamera(GameCamera* camera) {
    camera->SetTargetChara(0);
    camera->GetActionParamChange()->End();
    camera->StopAttention(0);
    mCameraActive = 0;
}

// Can the skill hit the target.
inline bool EnemyQuarkFirst::IsHit(CharaTask* target, const db::Skill* skill) {
    if (target->IsRunning() && BattleTask::instance_->FindAttackHitSphere(this, target, skill, -1, 0.0f) >= 0) {
        return true;
    }
    return false;
}

inline void EnemyQuarkFirst::NotifyEvent(const EventFlag& flag) {
    if (!GetEventFlag(flag)) {
        SetEventFlag(flag, 1);
    }
}

EnemyQuarkFirst::EnemyQuarkFirst(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mPhase(0),
      mStance(STANCE_NONE),
      mNextStance(STANCE_FULL_GUARD),
      mStanceTimer(300.0f),
      mAttackDistance(60.0f),
      mWaitFrame(40),
      mChaseCancelFrame(200),
      mCounterWaitFrame(80),
      mNormalAttack(0),
      mPikeSkill(0),
      mJumpAttack(0),
      mSecond(0),
      mDebugDisp(0),
      mDebugLog(0),
      mAfterWarpAction(ACTION_MODE_NORMAL),
      mCameraActive(0),
      mManamia(0) {
    mBoss = 1;
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s", name);
    } else {
        sprintf(path, "/database/chara/special/db_enemy_quark_first.csv");
    }
    mDbFile.LoadRequest(path);
    mBs007aEfp.LoadRequest("ef_bs007a.efp");
    mBu047aEfp.LoadRequest("ef_bu047a.efp");
    mIsHomingTarget = 1;
    mSightEnabled = 0;
}

bool EnemyQuarkFirst::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mBs007aEfp.IsLoading() || mBu047aEfp.IsLoading()) {
        return false;
    }
    ReadParameter(mDbFile.GetBuffer(), mDbFile.GetSize());
    mStatus.mImmuneCondition |= CharaStatus::COND_STONE | CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_POISON | CharaStatus::COND_SLOW | CharaStatus::COND_WEAK_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW | CharaStatus::COND_STOP | CharaStatus::COND_SLIP;
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    StartIdle();
    mStatus.LearnSkill(2);
    mStatus.LearnSkill(3);
    int skillId = mJumpAttack->mId;
    SkillPack skill;
    skill.mSkillIds[0] = skillId;
    mStatus.SetSkillPack(3, skill);
    mStatus.SetTensionRate(2.0f);
    return true;
}

void EnemyQuarkFirst::ReadParameter(const char* text, unsigned int size) {
    atn::Csv csv(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "Manamia") == 0) {
            mManamia = PlayerManager::Order()->FindByScriptId(atn::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "NormalAttack") == 0) {
            mNormalAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "CounterAttack") == 0) {
            mCounterAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "PikeSkill") == 0) {
            mPikeSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "JumpAttack") == 0) {
            mJumpAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "StanceSkill") == 0) {
            mStanceSkill[0] = db::GetSkill(atoi(csv.GetNextCell()));
            mStanceSkill[1] = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "SecondScriptId") == 0) {
            mSecond = static_cast<EnemyQuarkSecond*>(
                EnemyManager::Order()->FindByScriptId(atoi(csv.GetNextCell())));
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "CounterWaitFrame") == 0) {
            mCounterWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackDistance") == 0) {
            mAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "ChaseCancelFrame") == 0) {
            mChaseCancelFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "FullGuardActNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardActNotifyFlag, csv);
        } else if (strcmp(cell, "FullGuardHitNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardHitNotifyFlag, csv);
        } else if (strcmp(cell, "FullGuardBreakNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardBreakNotifyFlag, csv);
        } else if (strcmp(cell, "PowerHitActNotifyFlag") == 0) {
            ReadEventFlag(mPowerHitActNotifyFlag, csv);
        } else if (strcmp(cell, "PowerHitHitNotifyFlag") == 0) {
            ReadEventFlag(mPowerHitHitNotifyFlag, csv);
        }
    } while (csv.NextLine());
}

void EnemyQuarkFirst::Execute() {
    float hpRate = mStatus.mHP / mStatus.GetMaxHP();
    if (hpRate <= 0.4f) {
        mPhase = 2;
    } else if (hpRate <= 0.6f) {
        mPhase = 1;
    } else {
        mPhase = 0;
    }
    SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_SK03B);
    SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_SK03C);
    mStatus.SetTensionRate(2.0f);
    if (mManamia != 0) {
        mManamia->GetStatus()->SetTensionRate(1.5f);
    }
    if (mAIData.mTarget == 0) {
        mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
        case CTRL_SUB_GUARD_COUNTER:
            if (mActionMode != ACTION_MODE_ATTACK) {
                mHitCount = 0;
                mIsMultiAttack = 0;
                mIsAttackNext = 0;
                mIsGuardCounter = 1;
                mHitId = BattleTask::instance_->GetHitId();
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_GUARD_COUNTER_ENEMY);
                SetSkill(skill);
                static_cast<chr::ControlGuardCounter*>(mControl.get())->SetGuarded(1);
                mActionMode = ACTION_MODE_ATTACK;
            }
            break;
        case CTRL_SUB_ATTACK_LAST_ONE:
            if (mActionMode != ACTION_MODE_ATTACK) {
                mActionMode = ACTION_MODE_ATTACK;
            }
            break;
        case CTRL_SUB_HIT_BACK_BULLET:
        case CTRL_SUB_GUARD:
            if (mActionMode != ACTION_MODE_NORMAL) {
                SetActionMode(ACTION_MODE_NORMAL);
            }
            break;
        }
    }
    UpdateActionMode();
    if ((mActionMode >= ACTION_MODE_WAIT && mActionMode <= ACTION_MODE_APPROACH) || mActionMode == ACTION_MODE_NORMAL ||
        mActionMode == ACTION_MODE_WARP) {
        if (mAIData.mTarget != 0) {
            mSightControl.SetTargetNode(mAIData.mTarget->GetModel(), "neck", atn::constant::VEC3_ZERO, 0.3f);
        }
    } else {
        mSightControl.ClearTarget(0.3f);
    }
    if (mCameraActive && mActionMode != ACTION_MODE_JUMP_ATTACK && mActionMode != ACTION_MODE_DEAD) {
        EndCamera(&GameTask::instance_->GetCamera());
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
}

int EnemyQuarkFirst::PreDamaged(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_DEAD || mActionMode == ACTION_MODE_WARP ||
        IsDead()) {
        return false;
    }
    int isForceKept = 0;
    if (mStance == STANCE_FULL_GUARD) {
        if (info.mSkill->mCondition.Check(CharaStatus::COND_GUARD_BREAK)) {
            mStance = STANCE_NONE;
            mStanceTimer = 300.0f;
            SkillEffectManager::instance_->Stop(this, mStanceSkill[1]);
            NotifyEvent(mFullGuardBreakNotifyFlag);
            isForceKept = 1;
        } else {
            if (mActionMode != ACTION_MODE_CHANGE_STANCE) {
                info.mIsGuarded = 1;
                info.mForce *= 0.01f;
                isForceKept = 1;
            }
            NotifyEvent(mFullGuardHitNotifyFlag);
        }
    }
    if (!isForceKept) {
        info.mForce *= 0.0f;
    }
    mStatus.LearnSkill(2);
    mStatus.LearnSkill(3);
    return true;
}

void EnemyQuarkFirst::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
        atn::Vector3 force = info.mDirection * 5.0f;
        force.y = 0.0f;
        mPushVelocity = force;
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            StartDamageReaction(mPushVelocity, -1);
        }
        if (mCtrlModeSub == CTRL_SUB_GUARD_COUNTER && mActionMode != ACTION_MODE_ATTACK) {
            mHitId = BattleTask::instance_->GetHitId();
            mRestHitNum = 8;
            mIsAttackNext = 0;
            mIsMultiAttack = 0;
            mIsGuardCounter = 1;
            mIsStrongAttack = 0;
            mAttackPowerRate = 1.0f;
            mTarget = mAIData.mTarget;
            mHitCount = 0;
            SetProgramControl(new (MEMORY_TAG_3, "", "", 0)
                                  chr::ControlAttackLastOne(this, -info.mDirection, mTarget, 10, mCounterAttack));
            mModel.SetMotionFrame(0, 12.0f);
        }
        if ((mCtrlModeSub >= CTRL_SUB_DAMAGE && mCtrlModeSub <= CTRL_SUB_KNOCKDOWN) ||
            mCtrlModeSub == CTRL_SUB_GUARD_COUNTER) {
            SetActionMode(ACTION_MODE_NORMAL);
        }
    }
}

void EnemyQuarkFirst::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_NORMAL);
}

// Angle between two angles, the short way round.
// The order of the constants shows a normal function that is always inlined.
float LerpAngle(float from, float to, float rate) {
    float difference = to - from;
    if (difference > (float)M_PI) {
        return rate * (difference - 2 * (float)M_PI) + from;
    } else if (difference < -(float)M_PI) {
        return rate * (2 * (float)M_PI + difference) + from;
    }
    return rate * difference + from;
}

// Turns to the current target; is the angle at or above the limit (degrees).
bool EnemyQuarkFirst::TurnToTarget(float rate, float limit) {
    if (mTarget != 0) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
            direction.Normalize();
        }
        float angle = LerpAngle(mRotation.y, atn::GetRotationFromDirection(direction).y, rate);
        float step = atn::NormalizeAngle(angle - mRotation.y);
        mRotation.y = angle;
        // BUG: the result is not stored, so the angle is not normalized.
        atn::NormalizeAngle(mRotation.y);
        if (fabsf(atn::RadToDeg(step)) >= limit) {
            return true;
        }
    }
    return false;
}

void EnemyQuarkFirst::SetActionMode(int mode) {
    mAction.Clear();
    mActionMode = mode;
    mTarget = 0;
    switch (mode) {
    case ACTION_MODE_NORMAL:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_WAIT:
        mGuard = mStance == STANCE_FULL_GUARD;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
        break;
    case ACTION_MODE_APPROACH:
        mGuard = 0;
        mTarget = mAIData.mTarget;
        mAIData.mPointMove.SetTarget(mTarget, mPosition, 0);
        mAIData.mPointMove.mGoalDistance = 30.0f;
        mAIData.mPointMove.Start();
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_ATTACK:
        mGuard = 0;
        mHitId = BattleTask::instance_->GetHitId();
        mRestHitNum = 8;
        mHitCount = 0;
        mIsAttackNext = 0;
        mIsMultiAttack = 0;
        mIsGuardCounter = 0;
        mAttackPowerRate = 1.0f;
        mIsStrongAttack = 0;
        mTarget = mAIData.mTarget;
        if (!mTarget->GetGuard() && mTarget->IsEnableKyoro()) {
            atn::Vector3 direction = mTarget->GetPosition() - mPosition;
            direction.y = 0.0f;
            direction.Normalize();
            SetProgramControl(new (MEMORY_TAG_3, "", "", 0)
                                  chr::ControlAttackLastOne(this, direction, mTarget, 9, mCounterAttack));
        } else {
            StartMultiAttack(mNormalAttack, mTarget->GetPosition(), 0.0f);
        }
        mHitCount = 0;
        break;
    case ACTION_MODE_JUMP_ATTACK: {
        mGuard = 0;
        mTarget = mAIData.mTarget;
        TurnToTarget(1.0f, 0.0f);
        atn::Vector3 position = mTarget->GetPosition();
        StartCharge(mJumpAttack, 0, &position);
        break;
    }
    case ACTION_MODE_CHANGE_STANCE: {
        mStance = mNextStance;
        mNextStance = (mNextStance + 1) % 2;
        mStanceTimer = 600.0f;
        if (mStance == STANCE_FULL_GUARD) {
            mStanceTimer = 300.0f;
        }
        SkillEffectManager::instance_->Stop(this, mStanceSkill[0]);
        SkillEffectManager::instance_->Stop(this, mStanceSkill[1]);
        Battle::ApplyResult damage;
        Battle::ApplySkillChara(&damage, mStanceSkill[mStance], this, this, 0, Battle::gNullFactor, 0, 0);
        if (mStance == STANCE_POWER_HIT) {
            NotifyEvent(mPowerHitActNotifyFlag);
        } else if (mStance == STANCE_FULL_GUARD) {
            mStatus.ClearCondition(CharaStatus::COND_GUARD_BREAK);
            EndGuardBreak();
            NotifyEvent(mFullGuardActNotifyFlag);
        }
        mGuard = 0;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SKS01A, 0.0f, 0, 0, 0.1f, 1);
        break;
    }
    case ACTION_MODE_WARP:
        mTarget = mAIData.mTarget;
        mAIData.mPointMove.SetTarget(mTarget, mPosition, 0);
        mAIData.mPointMove.mGoalDistance = 30.0f;
        mAIData.mPointMove.Start();
        mAction.mEnableControlMotion = 1;
        StartWarpEffect();
        break;
    case ACTION_MODE_DASH:
        mHitId = BattleTask::instance_->GetHitId();
        mRestHitNum = 8;
        mHitCount = 0;
        mIsAttackNext = 0;
        mIsMultiAttack = 0;
        mIsGuardCounter = 0;
        mIsStrongAttack = 0;
        mAttackPowerRate = 1.0f;
        mGuard = 0;
        mTarget = mAIData.mTarget;
        TurnToTarget(1.0f, 0.0f);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetMotionFrame(0, 0.0f);
        break;
    case ACTION_MODE_DEAD:
        SetDead();
        SetControlMode(CONTROL_MODE_AI);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_DMA01_02, 0.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->PlayBattleVoice(this, db::VoiceTable::VOICE_STRONG_ATTACK_1, 0, 1.0f, 10.0f);
        }
        break;
    }
}

void EnemyQuarkFirst::UpdateActionMode() {
    mAction.mTimer++;
    mStanceTimer -= atn::RenderConfig::instance_->GetFrameStep();
    if (mStanceTimer <= 0.0f && mCtrlMode == CONTROL_MODE_AI &&
        ((mActionMode >= ACTION_MODE_WAIT && mActionMode <= ACTION_MODE_APPROACH) ||
         mActionMode == ACTION_MODE_NORMAL)) {
        SetActionMode(ACTION_MODE_CHANGE_STANCE);
    }
    atn::Vector3 difference;
    if (mAIData.mTarget != 0) {
        difference = mAIData.mTarget->GetPosition() - mPosition;
    }
    switch (mActionMode) {
    case ACTION_MODE_NORMAL:
        if (CanFight() && mCtrlMode == CONTROL_MODE_AI) {
            if (mStance == STANCE_FULL_GUARD) {
                SetActionMode(ACTION_MODE_WAIT);
            } else if (mStatus.mTension >= 1.0f) {
                mMoveEnd.Set(0.0f, 0.0f, 0.0f);
                mAfterWarpAction = ACTION_MODE_JUMP_ATTACK;
                SetActionMode(ACTION_MODE_WARP);
            } else {
                SetActionMode(ACTION_MODE_APPROACH);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_WAIT:
        if (mAction.mIsEnd) {
            if (mStance == STANCE_FULL_GUARD) {
                SetActionMode(ACTION_MODE_WAIT);
            } else {
                SetActionMode(ACTION_MODE_APPROACH);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_APPROACH:
        if (mAIData.mTarget != mTarget) {
            SetActionMode(ACTION_MODE_APPROACH);
        } else if (mControl.get() == 0) {
            if (mAction.mIsEnd) {
                if (difference.GetSquareLength() < mAttackDistance * mAttackDistance) {
                    SetActionMode(ACTION_MODE_ATTACK);
                } else {
                    SetActionMode(ACTION_MODE_APPROACH);
                }
            } else if (mAction.mTimer > mChaseCancelFrame) {
                mAIData.mPointMove.Stop(0, 0, 0);
                int random = rand() % 100;
                if (SetDashPositions()) {
                    if (random < 60) {
                        SetActionMode(ACTION_MODE_DASH);
                    } else {
                        mAfterWarpAction = ACTION_MODE_APPROACH;
                        SetActionMode(ACTION_MODE_WARP);
                    }
                } else if (FindWarpPosition()) {
                    mAfterWarpAction = ACTION_MODE_APPROACH;
                    SetActionMode(ACTION_MODE_WARP);
                } else {
                    SetActionMode(ACTION_MODE_WAIT);
                }
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_ATTACK:
    case ACTION_MODE_JUMP_ATTACK:
        if (mAction.mIsEnd) {
            EndWarpEffect();
            SetActionMode(ACTION_MODE_WAIT);
            SetControlMode(CONTROL_MODE_AI);
        }
        UpdateAction();
        break;
    case ACTION_MODE_CHANGE_STANCE:
        if (mAction.mIsEnd) {
            if (mStance == STANCE_FULL_GUARD) {
                SetActionMode(ACTION_MODE_WAIT);
            } else {
                SetActionMode(ACTION_MODE_APPROACH);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_WARP:
        if (mAction.mIsEnd) {
            EndWarpEffect();
            SetActionMode(mAfterWarpAction);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DASH:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_WAIT);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        if (mAction.mIsEnd) {
            GameTask::instance_->SetLocalFlag(207, 1);
            Deactivate();
        }
        UpdateAction();
        break;
    default:
        SetActionMode(ACTION_MODE_NORMAL);
        break;
    }
}

void EnemyQuarkFirst::UpdateAction() {
    atn::Vector3 rotation = mRotation;
    float distance = 0.0f;
    float speed = 1.0f;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_WAIT:
            if (mAction.mTimer > mWaitFrame) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_APPROACH: {
            mAIData.mPointMove.Update();
            if (mAIData.mPointMove.IsStopped() != 0) {
                mAction.mIsEnd = 1;
            }
            atn::Vector3 move = mAIData.mPointMove.GetMoveVector();
            distance = move.GetSquareLength();
            if (distance > 0.0001f) {
                rotation = atn::GetRotationFromDirection(move.GetNormalize());
            } else {
                rotation = mRotation;
            }
            speed = 0.15f;
            break;
        }
        case ACTION_MODE_ATTACK:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_JUMP_ATTACK:
            mAction.mIsEnd = 1;
            break;
        case ACTION_MODE_CHANGE_STANCE:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotionSpeed(0, 1.0f);
                mModel.SetMotion(0, MOTION_ID::CH_SKS01B, 0.0f, 1, 0, 0.1f, 1);
            }
            if (mAction.mTimer > mCounterWaitFrame) {
                mAction.mIsEnd = 1;
            }
            if (mAction.mTimer == mCounterWaitFrame - 20) {
                EndWarpEffect();
            }
            break;
        case ACTION_MODE_WARP: {
            mAIData.mPointMove.Update();
            if (mAIData.mPointMove.IsStopped() != 0) {
                mAction.mIsEnd = 1;
            }
            atn::Vector3 move = mAIData.mPointMove.GetMoveVector();
            distance = move.GetSquareLength();
            if (distance > 0.0001f) {
                rotation = atn::GetRotationFromDirection(move.GetNormalize());
            } else {
                rotation = mRotation;
            }
            speed = 0.15f;
            if (mAction.mState == 0) {
                if (mAction.mTimer > 15) {
                    mPosition = mMoveEnd;
                    mAction.mState++;
                    mAction.mTimer = 0;
                }
            } else if (mAction.mTimer > 15) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_DASH:
            if (mAction.mState == 0) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState++;
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotionSpeed(0, 2.0f);
                    mModel.SetMotion(0, MOTION_ID::CH_SK04B, 0.0f, 0, 0, 0.1f, 1);
                } else if (mModel.GetMotionFrame(0) >= 22.0f) {
                    mPosition = mMoveEnd;
                } else if (mModel.GetMotionFrame(0) >= 20.0f) {
                    mPosition = atn::Lerp(mMoveStart, mMoveEnd, (mModel.GetMotionFrame(0) - 20.0f) / 2.0f);
                } else {
                    mPosition = mMoveStart;
                    TurnToTarget(0.2f, 0.0f);
                }
                if (mModel.GetMotionFrame(0) >= 21.0f && mModel.GetMotionFrame(0) <= 25.0f) {
                    BattleTask::instance_->Attack(this, mPikeSkill, mHitId, 0.0f, 30, -1);
                }
            } else if (mAction.mState == 1) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState++;
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotionSpeed(0, 1.0f);
                    mModel.SetMotion(0, MOTION_ID::CH_SK04C, 0.0f, 0, 0, 0.1f, 1);
                }
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_DEAD:
            if (mModel.GetMotionNo(0) != MOTION_ID::CH_SK05A) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotion(0, MOTION_ID::CH_SK05A, 0.0f, 0, 1, 0.1f, 1);
                    mModel.SetMotionSpeed(0, 0.5f);
                    mPosition.Set(0.0f, 0.0f, 0.0f);
                    mTarget = PlayerManager::instance_->GetCharaTop();
                    TurnToTarget(1.0f, 0.0f);
                    GameTask::instance_->SetLocalFlag(206, 1);
                    mSecond->StartAppearance();
                    mSecond->SetPosition(mPosition);
                    mSecond->SetRotation(mRotation);
                    atn::eff::nbEffGroup(&mBu047aEfp, 0);
                    atn::EffectManager::instance_->PlayEfp(mBu047aEfp, &mModel, 1.0f);
                    atn::EffectManager::instance_->GroupSkip(&mBu047aEfp, 0, 10);
                    atn::SE::Play("SE_DG040_105", 1.0f, 0, -1);
                    BattleTask* battle = BattleTask::instance_;
                    battle->Explode(PlayerManager::instance_->GetCharaTop(),
                                    db::GetSkill(db::SKILL_ID_QUARK_EVENT_HEAL), battle->GetHitId(), mPosition,
                                    mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
                    return;
                }
            } else {
                GameCamera* camera = &GameTask::instance_->GetCamera();
                if (mAction.mState == 0) {
                    if (mModel.GetMotionFrame(0) >= 50.0f) {
                        GameTask::instance_->StartFadeColor(-1, 20, 0, -100.0f);
                        mAction.mState++;
                    }
                } else if (mAction.mState == 1) {
                    if (mModel.GetMotionFrame(0) >= 60.0f) {
                        SetVisible(0);
                        atn::EffectManager::instance_->GroupClear(&mBu047aEfp, 0, 0);
                        GameTask::instance_->StartFadeIn(60, 5, -100.0f);
                        mAction.mState++;
                    }
                } else if (!mSecond->mIsAppearing) {
                    mAction.mIsEnd = 1;
                    if (mCameraActive) {
                        EndCamera(camera);
                    }
                }
                if (!mAction.mIsEnd) {
                    atn::Vector3 position = mPosition;
                    position.y += 15.0f;
                    if (mCameraActive == 0) {
                        GameCamera::Param param = camera->GetDefaultParam();
                        param.mPitch = 0.0f;
                        param.mAngleOfView = 0.7853982f;
                        param.mLength = 15.0f;
                        param.mOffsetY = 8.0f;
                        camera->SetTargetChara(this);
                        camera->StartParamChange(param, 0.05f);
                        camera->StartAttention(position);
                        mCameraActive = 1;
                    } else {
                        camera->SetTargetChara(this);
                        camera->GetAttention().mPosition = position;
                    }
                }
                return;
            }
            break;
        }
    } else {
        switch (mActionMode) {
        case ACTION_MODE_ATTACK:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (IsHitFrame()) {
                if (mControl && mControl->GetHitIndex() > mHitCount) {
                    mHitCount = mControl->GetHitIndex();
                    mRestHitNum = 8;
                    mHitId = BattleTask::instance_->GetHitId();
                }
                CalcBaseMatrix();
                if (mCtrlModeSub == CTRL_SUB_ATTACK_LAST_ONE && mModel.GetMotionNo(0) == MOTION_ID::CH_ATS09_00 &&
                    mControl->GetHitIndex() == 0 &&
                    !mTarget->GetGuard()) {
                    if (IsHit(mTarget, db::GetSkill(db::SKILL_ID_FINISHING_LAUNCH)) &&
                        !(mTarget->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
                          mTarget->GetCtrlModeSub() == CTRL_SUB_DAMAGE_LAST_ONE)) {
                        mTarget->SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlDamageLastOne(
                            mTarget, GetDirection(), 9));
                        mTarget->GetModel()->SetMotionFrame(0, mModel.GetMotionFrame(0));
                    }
                }
                if (BattleTask::instance_->Attack(this, mSkill, mHitId, 0.0f, 30, -1) > 0 &&
                    mStance == STANCE_POWER_HIT) {
                    NotifyEvent(mPowerHitHitNotifyFlag);
                }
            }
            UpdateProgramControl();
            break;
        case ACTION_MODE_JUMP_ATTACK: {
            GameCamera* camera = &GameTask::Order()->GetCamera();
            if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                if (mCtrlModeSub == CTRL_SUB_CHARGE) {
                } else if (mCtrlModeSub == CTRL_SUB_CHARGE_ATTACK) {
                    atn::Vector3 position = mPosition;
                    position.y += 15.0f;
                    if (mCameraActive == 0) {
                        GameCamera::Param param = camera->GetDefaultParam();
                        param.mPitch = -0.43633232f;
                        param.mAngleOfView = 0.7853982f;
                        param.mLength = 15.0f;
                        param.mOffsetY = 8.0f;
                        camera->SetTargetChara(this);
                        camera->StartParamChange(param, 0.05f);
                        atn::Vector3 attention = mPosition;
                        attention.y += 25.0f;
                        camera->StartAttention(attention);
                        mCameraActive = 1;
                    } else {
                        camera->SetTargetChara(this);
                        camera->GetAttention().mPosition = position;
                    }
                } else {
                    mAction.mIsEnd = 1;
                }
            } else {
                mAction.mIsEnd = 1;
            }
            UpdateProgramControl();
            break;
        }
        default:
            UpdateAutoMove();
            break;
        }
        return;
    }
    MoveWithTurn(distance, rotation, mMoveSpeed * speed, 0);
}

bool EnemyQuarkFirst::SetDashPositions() {
    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
    direction.y = 0.0f;
    float length = direction.GetLength();
    if (length > 12.0f) {
        direction.Normalize();
        atn::ColliResult entry;
        atn::Vector3 start = mPosition;
        start.y += 5.0f;
        atn::Vector3 end = start;
        end += direction * (length - 12.0f);
        if (!atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mMoveStart = mPosition;
            mMoveEnd = end;
            mMoveEnd.y = mPosition.y;
            return true;
        }
    }
    return false;
}

void EnemyQuarkFirst::SetMindows(atn::MindowsFolder* folder) {
    folder = mMindows.CreateFolder("EnemyQuarkFirst");
    AddTransformMindows(folder);
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("DebugLog", &mDebugLog, 0, 0);
    folder->AddInt("ActionMode", &mActionMode, 0, 100000, 1, 0, 0);
    folder->AddInt("Phase", &mPhase, 0, 2, 1, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 500, 1, 0, 0);
    folder->AddInt("ChaseCancelFrame", &mChaseCancelFrame, 0, 500, 1, 0, 0);
    folder->AddFloat("AttackDistance", &mAttackDistance, 0.0f, 500.0f, 1.0f, 0, 0);
    folder->AddFloat("HP", &mStatus.mHP, 0.0f, 50000.0f, 1.0f, 0, 0);
}

int EnemyQuarkFirst::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                       const atn::Vector3& direction) const {
    if (mStance == STANCE_FULL_GUARD && !mStatus.IsDefenseDown()) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM) {
            return 2;
        }
        return mCtrlModeSub == CTRL_SUB_GUARD_COUNTER ? 3 : 1;
    }
    return 0;
}

int EnemyQuarkFirst::GetOverrideAttackBonus(int kind, const CharaTask* target) const {
    if (kind == 1 && mStance == STANCE_FULL_GUARD && mActionMode != ACTION_MODE_CHANGE_STANCE &&
        mActionMode != ACTION_MODE_ATTACK &&
        !mStatus.IsDefenseDown()) {
        return ATTACK_BONUS_GUARD_COUNTER;
    }
    return -1;
}

EnemyQuarkFirst::~EnemyQuarkFirst() {}
