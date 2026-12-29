#include "EnemyTasha.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ApplySkill.h"
#include "BattleTask.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "Random.h"
#include "SkillEffectManager.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"
#include "chr/ControlDamage.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

EnemyTasha::EnemyTasha(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point),
      mPhase(0),
      mLastCtrlMode(0),
      mStance(STANCE_NONE),
      mNextStance(1),
      mStanceTimer(300.0f),
      mUnk14F0(0.0f),
      mUnk14F4(0.0f),
      mUnk14F8(0.0f),
      mAttackDistance(60.0f),
      mWaitFrame(40),
      mAttackChanceFrame(20),
      mChaseCancelFrame(200),
      mJumpAttackDistance(40.0f),
      mWarpRadius(50.0f),
      mWarpAngleMin(60.0f),
      mWarpAngleMax(120.0f),
      mCounterWaitFrame(80),
      mIsCountering(false),
      mTurnsAtGetUp(false),
      mUnk1548(60.0f),
      mAttackChanceTimer(0),
      mDamagedTimer(0),
      mStanceHitCount(0),
      mBackstepDistance(20.0f),
      mNormalAttack(0),
      mCrossAttack(0),
      mJumpAttack(0),
      mCounterAttack(0),
      mSwordDanceAttackBegin(0),
      mSwordDanceAttackMiddle(0),
      mSwordDanceAttackFinish(0),
      mEventDamageSkill(0),
      mCurrentEventIndex(-1),
      mLastEventIndex(-1),
      mDebugDisp(0),
      mDebugLog(0),
      mBackstepDisRate(1.2f),
      mAttackTest(-1) {
    mBoss = 1;
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_enemy_tasha.csv\0");
    }
    mDbFile.LoadRequest(path);
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
    mSp007dEfp.LoadRequest("/effect/ef_sp007d.efp");
    mCm006Efp.LoadRequest("/effect/ef_cm006.efp");
    mEv027Efp.LoadRequest("/effect/ef_ev027.efp");
}

bool EnemyTasha::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mSp007dEfp.IsLoading() || mBs007aEfp.IsLoading() || mCm006Efp.IsLoading() || mEv027Efp.IsLoading()) {
        return false;
    }
    mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
    mStatus.mImmuneCondition |= CharaStatus::COND_STOP;
    unsigned int size = mDbFile.GetSize();
    ReadParameter(mDbFile.GetBuffer(), size);
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    StartIdle();
    return true;
}

void EnemyTasha::ReadParameter(const char* buffer, unsigned int size) {
    atn::Csv csv(buffer, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "NormalAttack") == 0) {
            mNormalAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "CrossAttack") == 0) {
            mCrossAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "JumpAttack") == 0) {
            mJumpAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "CounterAttack") == 0) {
            mCounterAttack = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "SwordDanceAttackBegin") == 0) {
            mSwordDanceAttackBegin = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "SwordDanceAttackMiddle") == 0) {
            mSwordDanceAttackMiddle = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "SwordDanceAttackFinish") == 0) {
            mSwordDanceAttackFinish = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "EventDamageSkillID") == 0) {
            mEventDamageSkill = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "StanceSkill") == 0) {
            mStanceSkill[0] = db::GetSkill(atoi(csv.GetNextCell()));
            mStanceSkill[1] = db::GetSkill(atoi(csv.GetNextCell()));
            mStanceSkill[2] = db::GetSkill(atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "WaitFrame") == 0) {
            mWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "CounterWaitFrame") == 0) {
            mCounterWaitFrame = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackDistance") == 0) {
            mAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "JumpAttackDistance") == 0) {
            mJumpAttackDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "WarpRadius") == 0) {
            mWarpRadius = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "WarpAngleMin") == 0) {
            mWarpAngleMin = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "WarpAngleMax") == 0) {
            mWarpAngleMax = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "AttackChanceFrame") == 0) {
            mAttackChanceFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "ChaseCancelFrame") == 0) {
            mChaseCancelFrame = atn::atoi(csv.GetNextCell());
        } else if (strcmp(cell, "Event") == 0) {
            EventParam event;
            event.mStartFlag.mFlagNo = atoi(csv.GetNextCell());
            event.mResultFlag.mFlagNo = atoi(csv.GetNextCell());
            event.mStartFlag.mType = 0;
            event.mResultFlag.mType = 0;
            event.mHpRate = atn::atof(csv.GetNextCell());
            mEvent.push_back(event);
        } else if (strcmp(cell, "ProvokeNotifyFlag") == 0) {
            ReadEventFlag(mProvokeNotifyFlag, csv);
        } else if (strcmp(cell, "FullGuardActNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardActNotifyFlag, csv);
        } else if (strcmp(cell, "FullGuardHitNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardHitNotifyFlag, csv);
        } else if (strcmp(cell, "FullGuardBreakNotifyFlag") == 0) {
            ReadEventFlag(mFullGuardBreakNotifyFlag, csv);
        } else if (strcmp(cell, "HasteActNotifyFlag") == 0) {
            ReadEventFlag(mHasteActNotifyFlag, csv);
        } else if (strcmp(cell, "HasteHitNotifyFlag") == 0) {
            ReadEventFlag(mHasteHitNotifyFlag, csv);
        } else if (strcmp(cell, "HasteBreakNotifyFlag") == 0) {
            ReadEventFlag(mHasteBreakNotifyFlag, csv);
        } else if (strcmp(cell, "HasteStateNotifyFlag") == 0) {
            ReadEventFlag(mHasteStateNotifyFlag, csv);
        } else if (strcmp(cell, "PowerHitActNotifyFlag") == 0) {
            ReadEventFlag(mPowerHitActNotifyFlag, csv);
        } else if (strcmp(cell, "PowerHitHitNotifyFlag") == 0) {
            ReadEventFlag(mPowerHitHitNotifyFlag, csv);
        }
    } while (csv.NextLine());
}

inline void EnemyTasha::StartEvent() {
    for (unsigned int i = 0; i < mEvent.size(); i++) {
        const EventParam& event = mEvent[i];
        if (GetEventFlag(event.mStartFlag) == 0) {
            SetEventFlag(event.mStartFlag, 1);
            mCurrentEventIndex = i;
            break;
        }
    }
}

void EnemyTasha::Execute() {
    SetUntargetable(mAIData.mBattleMode == 0);
    if (mAIData.mBattleMode == 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0 && player->GetCtrlMode() == CONTROL_MODE_LOCK) {
            SetEventFlag(mProvokeNotifyFlag, 0);
            SetEventFlag(mFullGuardActNotifyFlag, 0);
            SetEventFlag(mFullGuardHitNotifyFlag, 0);
            SetEventFlag(mFullGuardBreakNotifyFlag, 0);
            SetEventFlag(mHasteActNotifyFlag, 0);
            SetEventFlag(mHasteHitNotifyFlag, 0);
            SetEventFlag(mHasteBreakNotifyFlag, 0);
            SetEventFlag(mHasteStateNotifyFlag, 0);
            SetEventFlag(mPowerHitActNotifyFlag, 0);
            SetEventFlag(mPowerHitHitNotifyFlag, 0);
            mPhase = 0;
            mStance = STANCE_NONE;
            mLastEventIndex = -1;
        }
    }
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && mAIData.mBattleMode == 0) {
        SetActionMode(ACTION_MODE_IDLE);
    }
    if (mCurrentEventIndex >= 0) {
        const EventParam& event = mEvent[mCurrentEventIndex];
        if (GetEventFlag(event.mStartFlag) != 1) {
            if (GetEventFlag(event.mResultFlag) == 1) {
                mLastEventIndex = mCurrentEventIndex;
                mPhase++;
                mStatus.mHP -= 0.01f * mStatus.GetMaxHP();
            } else {
                mStatus.mHP += 0.05f * mStatus.GetMaxHP();
                if (mEventDamageSkill != 0) {
                    atn::Vector3 position = mAIData.mTarget->GetPosition() +
                                            atn::GetFront(mAIData.mTarget->GetRotation());
                    BattleTask* battle = BattleTask::instance_;
                    battle->Explode(this, mEventDamageSkill, battle->GetHitId(), position, mRotation, 0.0f, 0, 30, -1,
                                    -1, 1.0f);
                }
            }
            mCurrentEventIndex = -1;
            SetActionMode(ACTION_MODE_IDLE);
            mStance = STANCE_NONE;
            mStanceTimer = 0.0f;
        }
    }
    if (mLastCtrlMode != mCtrlMode) {
        mLastCtrlMode = mCtrlMode;
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mPrevCtrlMode == CONTROL_MODE_AI) {
            if (mLastSetMode == ACTION_MODE_CHANGE_STANCE) {
                atn::EffectManager::instance_->GroupClear(this, 5, 1);
            }
            if (mModel.GetMotionNo(0) == MOTION_ID::CH_ASA08) {
                mTurnsAtGetUp = true;
            }
        }
    }
    if (mTurnsAtGetUp && mControl.get() == 0) {
        StartGetUp();
        mRotation.y = atn::NormalizeAngle(mRotation.y + atn::math::DegreeToRadian(49.5f));
        mTurnsAtGetUp = false;
    }
    TargetPlayer();
    if (IsHaste() && IsAttackedBy(mAIData.mTarget)) {
        ClearEffect(mActionMode);
        SetActionMode(ACTION_MODE_WARP);
    }
    UpdateActionMode();
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
    if (IsNextEventHP()) {
        StartEvent();
    }
    if (mStance == STANCE_HASTE) {
        SetEventFlag(mHasteStateNotifyFlag, 1);
    } else {
        SetEventFlag(mHasteStateNotifyFlag, 0);
    }
    if (mDamagedTimer > 0) {
        mDamagedTimer--;
    }
}

int EnemyTasha::PreDamaged(AttackInfo& info) {
    if (mActionMode == ACTION_MODE_CHANGE_STANCE) {
        return 0;
    }
    CharaTask* attacker = info.mAttacker;
    atn::Vector3 direction = attacker->GetPosition() - mPosition;
    direction = atn::GetRotationFromDirection(direction.GetNormalize());
    // Not used; the constant of RadToDeg is in the pool at this place.
    float angle = atn::RadToDeg(atn::NormalizeAngle(mRotation.y - direction.y));
    if (mAIData.mTarget == 0) {
        mAIData.mTarget = info.mAttacker;
    }
    switch (mStance) {
    case STANCE_FULL_GUARD:
        if (info.mSkill->mCondition.Check(CharaStatus::COND_GUARD_BREAK)) {
            mStance = STANCE_NONE;
            mStanceTimer = 300.0f;
            SkillEffectManager::GetInstance()->Stop(this, mStanceSkill[1]);
            if (GetEventFlag(mFullGuardBreakNotifyFlag) == 0) {
                SetEventFlag(mFullGuardBreakNotifyFlag, 1);
            }
        } else {
            info.mIsGuarded = 1;
            if (GetEventFlag(mFullGuardHitNotifyFlag) == 0) {
                SetEventFlag(mFullGuardHitNotifyFlag, 1);
            }
        }
        break;
    case STANCE_HASTE: {
        const db::Skill* skill = info.mSkill;
        if (skill != 0 && skill->mId >= db::SKILL_ID_GATHERING_EXPLOSION_1 &&
            skill->mId <= db::SKILL_ID_GATHERING_EXPLOSION_3) {
            return 0;
        }
        if (info.mSkill->mCondition.Check(CharaStatus::COND_SLOW) ||
            info.mSkill->mCondition.Check(CharaStatus::COND_WEAK_SLOW) ||
            info.mSkill->mCondition.Check(CharaStatus::COND_GATHERING_SLOW)) {
            mStance = STANCE_NONE;
            mStanceTimer = 300.0f;
            SkillEffectManager::GetInstance()->Stop(this, mStanceSkill[2]);
            if (GetEventFlag(mHasteBreakNotifyFlag) == 0) {
                SetEventFlag(mHasteBreakNotifyFlag, 1);
            }
        } else {
            ClearEffect(mActionMode);
            SetActionMode(ACTION_MODE_WARP);
            return 0;
        }
        break;
    }
    }
    if ((IsSkillAction() && !(mActionMode == ACTION_MODE_SWORD_DANCE_FINISH && mAction.mState == 1) &&
         info.mAttacker->GetCtrlModeSub() != CTRL_SUB_GUARD_COUNTER && mActionMode != ACTION_MODE_CHANGE_STANCE) ||
        mTurnsAtGetUp) {
        info.mForce *= 0.0f;
    }
    if (mActionMode == ACTION_MODE_BACK_STEP) {
        info.mForce *= 0.0f;
    }
    return 1;
}

void EnemyTasha::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        if (mPhase < 2) {
            int next = mLastEventIndex + 1;
            if (next < (int)mEvent.size()) {
                float hp = mStatus.GetMaxHP() * (mEvent[next].mHpRate - 0.01f);
                if (mStatus.mHP < hp) {
                    mStatus.mHP = hp;
                }
            }
            mStatus.ClearCondition(CharaStatus::COND_DEAD);
        } else {
            SetActionMode(ACTION_MODE_DEAD);
            StartKnockdown(info.mDirection * 6.0f, -1, 0);
        }
    } else if (!info.mForce.IsZero() || mIsCountering) {
        mDamagedTimer = 60;
        switch (mStance) {
        case STANCE_NONE:
        case STANCE_POWER_HIT:
            mStanceHitCount++;
            if (mStanceHitCount >= 3) {
                mStanceHitCount = 0;
                SetActionMode(ACTION_MODE_BACK_STEP);
                SetControlMode(CONTROL_MODE_AI);
            } else {
                SetActionMode(ACTION_MODE_IDLE);
            }
            break;
        case STANCE_FULL_GUARD:
            mStanceHitCount++;
            if (mStanceHitCount >= 1 && info.mKind == AttackInfo::KIND_ATTACK) {
                info.mAttacker->StartGuarded(1);
                mStanceHitCount = 0;
                mIsCountering = true;
            }
            SetActionMode(mIsCountering ? ACTION_MODE_COUNTER_ATTACK : ACTION_MODE_IDLE);
            mIsCountering = false;
            break;
        default:
            mStanceHitCount = 0;
            SetActionMode(ACTION_MODE_IDLE);
            break;
        }
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            StartDamageReaction(mPushVelocity * 0.5f, -1);
        }
    }
    int next = mLastEventIndex + 1;
    if (next < (int)mEvent.size()) {
        float hp = mStatus.GetMaxHP() * (mEvent[next].mHpRate - 0.01f);
        if (mStatus.mHP < hp) {
            mStatus.mHP = hp;
        }
    }
}

void EnemyTasha::TargetPlayer() {
    mAIData.mTarget = PlayerManager::instance_->GetCharaTop();
    mTarget = mAIData.mTarget;
}

void EnemyTasha::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
}

bool EnemyTasha::TurnToTarget(float rate, float limit) {
    if (mAIData.mTarget != 0) {
        atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
        if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
            direction.Normalize();
        }
        float target = atn::GetRotationFromDirection(direction).y;
        float current = mRotation.y;
        float angle = atn::LerpAngle(current, target, rate);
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

void EnemyTasha::SelectMovePosition(float radius) {
    atn::Vector3 direction(0.0f, 0.0f, 0.0f);
    atn::Vector3 target = mAIData.mTarget->GetPosition();
    atn::Vector3 difference = target - mPosition;
    int count = 0;
    for (;;) {
        if (count++ == 10) {
            mWarpPosition = mPosition + atn::GetFront(mRotation);
            return;
        }
        float sign = rand() % 2 == 0 ? 1.0f : -1.0f;
        float angle = sign * atn::math::DegreeToRadian((mWarpAngleMax - mWarpAngleMin) * RANDOM_RATE() + mWarpAngleMin);
        if (!(fabsf(difference.GetSquareLength()) < FLT_EPSILON)) {
            direction = difference.GetNormalize();
        }
        direction.Transform(atn::RotMatrix('y', angle));
        mWarpPosition = target + radius * direction;
        if (!IsWall(target, mWarpPosition)) {
            return;
        }
    }
}

void EnemyTasha::SetActionMode(int mode) {
    mAction.Clear();
    mLastSetMode = mode;
    StoreActionMode(mode);
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_WAIT:
        SetGuard(1);
        StartMotion(MOTION_ID::CH_GMS01, 1, 0.0f);
        break;
    case ACTION_MODE_APPROACH:
        SetGuard(0);
        TargetPlayer();
        mAIData.mPointMove.SetTarget(mTarget, mPosition, 0);
        mAIData.mPointMove.mGoalDistance = 30.0f;
        mAIData.mPointMove.Start();
        mAction.mEnableControlMotion = 1;
        break;
    case ACTION_MODE_NORMAL_ATTACK:
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        StartMotion(MOTION_ID::CH_ATS00, 0, 1.0f);
        break;
    case ACTION_MODE_CROSS_ATTACK:
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        StartMotion(MOTION_ID::CH_SK01A, 0, 1.0f);
        break;
    case ACTION_MODE_JUMP_ATTACK:
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        StartMotion(MOTION_ID::CH_SK01B, 0, 0.8f);
        break;
    case ACTION_MODE_SWORD_DANCE:
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        mHitCount = 0;
        StartMotion(MOTION_ID::CH_ATS00_02, 0, 1.0f);
        break;
    case ACTION_MODE_CHANGE_STANCE: {
        mStance = mNextStance;
        mStanceTimer = 600.0f;
        mNextStance = (mNextStance + 1) % 3;
        SkillEffectManager::GetInstance()->Stop(this, mStanceSkill[0]);
        SkillEffectManager::GetInstance()->Stop(this, mStanceSkill[1]);
        SkillEffectManager::GetInstance()->Stop(this, mStanceSkill[2]);
        Battle::ApplyResult result;
        Battle::ApplySkillChara(&result, mStanceSkill[mStance], this, this, 0, Battle::gNullFactor, 0, 0);
        if (mStance == STANCE_POWER_HIT) {
            if (GetEventFlag(mPowerHitActNotifyFlag) == 0) {
                SetEventFlag(mPowerHitActNotifyFlag, 1);
            }
        } else if (mStance == STANCE_FULL_GUARD) {
            if (GetEventFlag(mFullGuardActNotifyFlag) == 0) {
                SetEventFlag(mFullGuardActNotifyFlag, 1);
            }
        } else if (mStance == STANCE_HASTE) {
            if (GetEventFlag(mHasteActNotifyFlag) == 0) {
                SetEventFlag(mHasteActNotifyFlag, 1);
            }
        }
        SetGuard(0);
        StartMotion(MOTION_ID::CH_SKS01A, 0, 1.0f);
        break;
    }
    case ACTION_MODE_COUNTER_ATTACK:
        SetControlMode(CONTROL_MODE_AI);
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        mHitId = BattleTask::Order()->GetHitId();
        StartMotion(MOTION_ID::CH_SKA06, 0, 1.0f);
        break;
    case ACTION_MODE_SWORD_DANCE_FINISH:
        SetGuard(0);
        TurnToTarget(0.3f, 0.0f);
        mHitCount = 0;
        StartMotion(MOTION_ID::CH_ATS01, 0, 1.0f);
        break;
    case ACTION_MODE_BACK_STEP:
        if (mDamagedTimer > 0) {
            mBackstepDistance = 20.0f * mBackstepDisRate;
        } else {
            mBackstepDistance = 20.0f;
        }
        TurnToTarget(1.0f, 0.0f);
        StartMotion(MOTION_ID::CH_AVA02, 0, 0.6f);
        SelectMovePosition(30.0f);
        mRotation.y = atn::GetRotationFromDirection(mWarpPosition - mPosition).y;
        break;
    case ACTION_MODE_WARP:
        if (GetEventFlag(mHasteHitNotifyFlag) == 0) {
            SetEventFlag(mHasteHitNotifyFlag, 1);
        }
        mModel.ClearMotion(0, 0.0f);
        StartMotion(MOTION_ID::CH_AVA02, 0, 1.0f);
        PlayActionEffect(mActionMode);
        SelectMovePosition(mWarpRadius);
        break;
    case ACTION_MODE_WARP_ATTACK:
        SetGuard(0);
        TurnToTarget(1.0f, 0.0f);
        StartMotion(MOTION_ID::CH_SK04A, 0, 1.0f);
        mModel.SetMotionFrame(0, 10.0f);
        break;
    case ACTION_MODE_DEAD:
        SetDead();
        break;
    }
}

inline int EnemyTasha::SelectAttack() const {
    int count = 2;
    int attack = mAttackTest;
    if (mPhase >= 1) {
        count = 4;
    }
    if (attack == -1) {
        attack = rand() % count;
    }
    return attack;
}

void EnemyTasha::UpdateActionMode() {
    mAction.mTimer++;
    if (mAIData.mTarget != 0 && mAIData.mTarget->IsDead() && mActionMode >= ACTION_MODE_IDLE &&
        mActionMode <= ACTION_MODE_APPROACH &&
        mCtrlMode != CONTROL_MODE_PROGRAM) {
        SetActionMode(ACTION_MODE_IDLE);
        StartOneMotionTarget(MOTION_ID::CH_SK01C, &mAIData.mTarget->GetModel()->GetMatrix(), 0);
        mModel.SetMotionSpeed(0, 1.2f);
    }
    if (mAIData.mBattleMode != 0) {
        mStanceTimer -= atn::RenderConfig::instance_->GetFrameStep();
        if (mStanceTimer <= 0.0f && mCtrlMode == CONTROL_MODE_AI && mActionMode >= ACTION_MODE_IDLE &&
            mActionMode <= ACTION_MODE_APPROACH) {
            SetActionMode(ACTION_MODE_CHANGE_STANCE);
        }
    }
    atn::Vector3 difference;
    if (mAIData.mTarget != 0) {
        difference = mAIData.mTarget->GetPosition() - mPosition;
    }
    switch (mActionMode) {
    case ACTION_MODE_IDLE:
        if (CanFight() && mCtrlMode == CONTROL_MODE_AI) {
            SetActionMode(ACTION_MODE_APPROACH);
        }
        UpdateAction();
        break;
    case ACTION_MODE_WAIT:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_APPROACH);
        }
        UpdateAction();
        break;
    case ACTION_MODE_APPROACH:
        if (mAIData.mTarget != mTarget) {
            SetActionMode(ACTION_MODE_APPROACH);
        } else if (mControl.get() == 0) {
            if (mAction.mIsEnd) {
                if (difference.GetSquareLength() < mAttackDistance * mAttackDistance) {
                    switch (SelectAttack()) {
                    case 0:
                        SetActionMode(ACTION_MODE_NORMAL_ATTACK);
                        break;
                    case 1:
                        SetActionMode(ACTION_MODE_CROSS_ATTACK);
                        break;
                    default:
                        SetActionMode(ACTION_MODE_SWORD_DANCE);
                        break;
                    }
                } else {
                    SetActionMode(ACTION_MODE_APPROACH);
                }
            } else if (rand() % 10 == 0 || mAttackTest == 2) {
                if (difference.GetSquareLength() < mJumpAttackDistance * mJumpAttackDistance &&
                    difference.GetSquareLength() > (mJumpAttackDistance - 10.0f) * (mJumpAttackDistance - 10.0f)) {
                    if (!IsWall(mPosition, mAIData.mTarget->GetPosition())) {
                        mAIData.mPointMove.Stop(0, 0, 0);
                        SetActionMode(ACTION_MODE_JUMP_ATTACK);
                    }
                }
            } else if (mAction.mTimer > mChaseCancelFrame) {
                mAIData.mPointMove.Stop(0, 0, 0);
                SetActionMode(ACTION_MODE_WAIT);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_NORMAL_ATTACK:
    case ACTION_MODE_CROSS_ATTACK:
    case ACTION_MODE_JUMP_ATTACK:
    case ACTION_MODE_SWORD_DANCE_FINISH:
        if (mAction.mIsEnd) {
            ClearEffect(mActionMode);
            SetActionMode(ACTION_MODE_WAIT);
        }
        UpdateAction();
        break;
    case ACTION_MODE_SWORD_DANCE:
        if (mAction.mIsEnd) {
            if (mHitCount != 0) {
                SetActionMode(ACTION_MODE_SWORD_DANCE_FINISH);
            } else {
                SetActionMode(ACTION_MODE_WAIT);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_CHANGE_STANCE:
        TurnToTarget(0.2f, 0.0f);
        if (mAction.mIsEnd) {
            if (rand() % 3 == 0) {
                SetActionMode(ACTION_MODE_APPROACH);
            } else {
                SetActionMode(ACTION_MODE_WAIT);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_COUNTER_ATTACK:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_WAIT);
        }
        UpdateAction();
        break;
    case ACTION_MODE_BACK_STEP:
        if (mAction.mIsEnd) {
            if (difference.GetSquareLength() < mJumpAttackDistance * mJumpAttackDistance &&
                !IsWall(mPosition, mAIData.mTarget->GetPosition())) {
                SetActionMode(ACTION_MODE_JUMP_ATTACK);
            } else {
                SetActionMode(ACTION_MODE_IDLE);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_WARP:
        if (mAction.mIsEnd) {
            ClearEffect(mActionMode);
            if (mStance == STANCE_HASTE && PrepareWarpAttack()) {
                SetActionMode(ACTION_MODE_WARP_ATTACK);
            } else {
                SetActionMode(ACTION_MODE_IDLE);
            }
        }
        UpdateAction();
        break;
    case ACTION_MODE_WARP_ATTACK:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_WAIT);
        }
        UpdateAction();
        break;
    case ACTION_MODE_DEAD:
        if (mAction.mIsEnd) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        UpdateAction();
        break;
    default:
        SetActionMode(ACTION_MODE_IDLE);
        break;
    }
}

void EnemyTasha::UpdateAction() {
    float speed = 0.0f;
    float speedRate = 1.0f;
    atn::Vector3 rotation = mRotation;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
        case ACTION_MODE_WAIT:
            if (mAction.mTimer % 15 >= 10) {
                if (TurnToTarget(0.4f, 3.0f)) {
                    mModel.SetMotionSpeed(0, 2.0f);
                } else {
                    mModel.SetMotionSpeed(0, 0.0f);
                }
            }
            if (mAction.mTimer > mWaitFrame) {
                mAction.mIsEnd = 1;
            }
            break;
        case ACTION_MODE_APPROACH: {
            if (mStance == STANCE_HASTE) {
                speedRate = 1.5f;
            }
            mAIData.mPointMove.Update();
            if (mAIData.mPointMove.IsStopped() != 0) {
                mAction.mIsEnd = 1;
            }
            atn::Vector3 direction = mAIData.mPointMove.GetMoveVector();
            speed = direction.GetSquareLength();
            if (speed > 0.0001f) {
                rotation = atn::GetRotationFromDirection(direction.GetNormalize());
            } else {
                rotation = mRotation;
            }
            break;
        }
        case ACTION_MODE_NORMAL_ATTACK:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (mModel.GetMotionFrame(0) >= 9.0f && mModel.GetMotionFrame(0) <= 10.0f) {
                CalcBaseMatrix();
                if (BattleTask::instance_->Attack(0, 0, this, mNormalAttack, mHitId, 0.0f, 30, -1) > 0 &&
                    mStance == STANCE_POWER_HIT &&
                    GetEventFlag(mPowerHitHitNotifyFlag) == 0) {
                    SetEventFlag(mPowerHitHitNotifyFlag, 1);
                }
            }
            break;
        case ACTION_MODE_CROSS_ATTACK: {
            int count = 0;
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (mModel.GetMotionFrame(0) >= 9.0f && mModel.GetMotionFrame(0) <= 10.0f) {
                count += BattleTask::instance_->Attack(0, 0, this, mCrossAttack, mHitId, 0.0f, 3, -1);
            }
            if (mModel.GetMotionFrame(0) >= 14.0f && mModel.GetMotionFrame(0) <= 15.0f) {
                count += BattleTask::instance_->Attack(0, 0, this, mNormalAttack, mHitId, 0.0f, 30, -1);
            }
            if (count > 0 && mStance == STANCE_POWER_HIT && GetEventFlag(mPowerHitHitNotifyFlag) == 0) {
                SetEventFlag(mPowerHitHitNotifyFlag, 1);
            }
            break;
        }
        case ACTION_MODE_JUMP_ATTACK:
            if (mModel.GetMotionFrame(0) < 30.0f) {
                atn::Vector3 move(0.0f, 0.0f, 1.0f);
                move.Transform(atn::EulerMatrix(mRotation));
                mPosition += move;
            }
            if (mModel.GetMotionFrame(0) >= 26.0f && mModel.GetMotionFrame(0) <= 27.0f) {
                PlayActionEffect(mActionMode);
            }
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (mAction.mState == 0 && mModel.GetMotionFrame(0) >= 22.0f) {
                mAction.mState++;
                BattleTask::instance_->Explode(this, mJumpAttack, mHitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1,
                                               1.0f);
            }
            break;
        case ACTION_MODE_SWORD_DANCE:
            switch (mAction.mState) {
            case 0:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 10.0f) {
                    mAction.mState++;
                    StartMotion(MOTION_ID::CH_ATS00, 0, 1.0f);
                } else if (mAction.mState == 0 && mModel.GetMotionFrame(0) >= 9.0f &&
                           mModel.GetMotionFrame(0) <= 10.0f) {
                    mHitCount += BattleTask::instance_->Attack(0, 0, this, mSwordDanceAttackBegin, mHitId, 0.0f, 5, -1);
                }
                break;
            case 1:
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 5.0f) {
                    mAction.mState++;
                    StartMotion(MOTION_ID::CH_ATS00BL, 0, 1.0f);
                } else if (mAction.mState == 1 && mModel.GetMotionFrame(0) >= 9.0f &&
                           mModel.GetMotionFrame(0) <= 10.0f) {
                    mHitCount += BattleTask::instance_->Attack(0, 0, this, mSwordDanceAttackBegin, mHitId, 0.0f, 5, -1);
                }
                break;
            case 2:
                if ((mHitCount != 0 && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 5.0f) ||
                    mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                } else if (mAction.mState == 2 && mModel.GetMotionFrame(0) >= 15.0f &&
                           mModel.GetMotionFrame(0) <= 16.0f) {
                    mHitCount +=
                        BattleTask::instance_->Attack(0, 0, this, mSwordDanceAttackMiddle, mHitId, 0.0f, 5, -1);
                }
                break;
            }
            break;
        case ACTION_MODE_SWORD_DANCE_FINISH:
            if (mAction.mState == 0) {
                if (mHitCount == 0 && mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 6.0f) {
                    float frame = mModel.GetMotionFrame(0);
                    mAttackChanceTimer = mAttackChanceFrame / 2;
                    mModel.SetMotionSpeed(0, 6.0f / (6.0f + mAttackChanceTimer));
                    float over = frame - (mModel.GetMotionEndFrame(0) - 6.0f);
                    if (over * (6.0f + mAttackChanceTimer) / 6.0f >= 6.0f) {
                        mAction.mState = 1;
                    }
                }
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState = 1;
                    if (mHitCount != 0) {
                        SetEventFlag(mProvokeNotifyFlag, 1);
                        mAttackChanceTimer = mAttackChanceFrame;
                        StartMotion(MOTION_ID::CH_SK03A, 0, 1.0f);
                    }
                } else {
                    atn::Vector3 move(0.0f, 0.0f, 40.0f / mModel.GetMotionEndFrame(0));
                    move.Transform(atn::EulerMatrix(mRotation));
                    mPosition += move;
                }
                if (mModel.GetMotionFrame(0) >= 24.0f && mModel.GetMotionFrame(0) <= 25.0f) {
                    mHitCount +=
                        BattleTask::instance_->Attack(0, 0, this, mSwordDanceAttackFinish, mHitId, 0.0f, 30, -1);
                }
            }
            if (mAction.mState == 1) {
                mAttackChanceTimer--;
                if (mAttackChanceTimer <= 0) {
                    mAction.mIsEnd = 1;
                    mAttackChanceTimer = 0;
                }
                if (mModel.GetMotionNo(0) == MOTION_ID::CH_SK03A && mModel.GetMotionFrame(0) >= 24.0f &&
                    mModel.GetMotionFrame(0) <= 25.0f) {
                    mModel.SetMotionSpeed(0, 0.6f);
                }
            }
            break;
        case ACTION_MODE_CHANGE_STANCE:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                StartMotion(MOTION_ID::CH_SKS01B, 1, 1.0f);
            }
            if (mAction.mTimer > mCounterWaitFrame) {
                mAction.mIsEnd = 1;
            }
            if (mAction.mTimer == mCounterWaitFrame - 20) {
                ClearEffect(mActionMode);
            }
            break;
        case ACTION_MODE_COUNTER_ATTACK:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            if (mModel.GetMotionFrame(0) >= 25.0f && mModel.GetMotionFrame(0) <= 27.0f) {
                BattleTask::instance_->Attack(0, 0, this, mCounterAttack, mHitId, 0.0f, 30, -1);
            }
            if (mModel.GetMotionFrame(0) >= 10.0f && mModel.GetMotionFrame(0) < 24.0f) {
                speed = 1.0f;
            }
            break;
        case ACTION_MODE_BACK_STEP:
            if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            } else if (mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0) - 5.0f) {
                atn::Vector3 move(0.0f, 0.0f, -mBackstepDistance / mModel.GetMotionEndFrame(0));
                move.Transform(atn::EulerMatrix(mRotation));
                mPosition += move;
            }
            break;
        case ACTION_MODE_WARP: {
            float frame = mModel.GetMotionFrame(0);
            TurnToTarget(1.0f, 0.0f);
            if (mAction.mState == 0) {
                if (frame > mModel.GetMotionEndFrame(0)) {
                    mPosition = mWarpPosition;
                    mModel.ClearMotion(0, 0.0f);
                    StartMotion(MOTION_ID::CH_AVA02, 0, 2.0f);
                    mAction.mState++;
                } else {
                    atn::Vector3 move(0.0f, 0.0f, -30.0f / mModel.GetMotionEndFrame(0));
                    move.Transform(atn::EulerMatrix(mRotation));
                    mPosition += move;
                }
            } else if (frame > mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        }
        case ACTION_MODE_WARP_ATTACK:
            if (mAction.mState == 0) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState++;
                    StartMotion(MOTION_ID::CH_SK04B, 0, 2.0f);
                } else if (mModel.GetMotionFrame(0) >= 22.0f) {
                    mPosition = mMoveEnd;
                } else if (mModel.GetMotionFrame(0) >= 20.0f) {
                    mPosition = atn::Lerp(mMoveStart, mMoveEnd, (mModel.GetMotionFrame(0) - 20.0f) / 2.0f);
                } else {
                    mPosition = mMoveStart;
                }
                if (mModel.GetMotionFrame(0) >= 21.0f && mModel.GetMotionFrame(0) <= 25.0f) {
                    BattleTask::instance_->Attack(0, 0, this, mNormalAttack, mHitId, 0.0f, 30, -1);
                }
            } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                mAction.mIsEnd = 1;
            }
            break;
        }
    } else {
        UpdateAutoMove();
        return;
    }
    MoveWithTurn(speed, rotation, mMoveSpeed * speedRate, 0);
}

bool EnemyTasha::PrepareWarpAttack() {
    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
    direction.y = 0.0f;
    float distance = direction.GetLength();
    if (distance > 12.0f) {
        direction.Normalize();
        atn::ColliResult entry;
        atn::Vector3 start = mPosition;
        start.y += 5.0f;
        atn::Vector3 end = start;
        end += direction * (distance - 12.0f);
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
            mMoveStart = mPosition;
            mMoveEnd = end;
            mMoveEnd.y = mPosition.y;
            return true;
        }
    }
    return false;
}

bool EnemyTasha::IsNextEventHP() {
    if (mCurrentEventIndex >= 0) {
        return false;
    }
    if (mAIData.mTarget == 0) {
        return false;
    }
    if (mAIData.mTarget->GetCtrlMode() != CONTROL_MODE_PROGRAM || !mAIData.mTarget->IsAttackingFrame()) {
        return false;
    }
    if (mAIData.mTarget->GetSkill() == 0) {
        return false;
    }
    float rate = mStatus.mHP / mStatus.GetMaxHP();
    for (int i = mEvent.size() - 1; i >= 0; i--) {
        const EventParam& event = mEvent[i];
        if (GetEventFlag(event.mStartFlag) == 0 && rate <= event.mHpRate) {
            return true;
        }
    }
    return false;
}

void EnemyTasha::StartMotion(int motionNo, int loop, float speed) {
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, speed);
    mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
}

void EnemyTasha::PlayActionEffect(int actionMode) {
    switch (actionMode) {
    case ACTION_MODE_JUMP_ATTACK: {
        atn::Vector3 offset(0.0f, 0.0f, 10.0f);
        offset.Transform(atn::EulerMatrix(mRotation));
        atn::eff::nbEffGroup(this, 1000);
        atn::EffectManager::instance_->PlayEfp(mCm006Efp, mPosition + offset, mRotation, 1.5f);
        break;
    }
    case ACTION_MODE_CHANGE_STANCE:
        atn::eff::nbEffGroup(this, 5);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::EffectManager::instance_->PlayEfp(mSp007dEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        break;
    case ACTION_MODE_WARP:
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
        break;
    }
}

void EnemyTasha::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = mMindows.CreateFolder("EnemyTasha");
    AddTransformMindows(folder);
    folder->AddBool("DebugDisp", &mDebugDisp, 0, 0);
    folder->AddBool("DebugLog", &mDebugLog, 0, 0);
    folder->AddInt("ActionMode", &mActionMode, 0, 100000, 1, 0, 0);
    folder->AddInt("AttackTest", &mAttackTest, -1, 1000, 1, 0, 0);
    folder->AddInt("Phase", &mPhase, 0, 2, 1, 0, 0);
    folder->AddInt("WaitFrame", &mWaitFrame, 0, 500, 1, 0, 0);
    folder->AddInt("ChaseCancelFrame", &mChaseCancelFrame, 0, 500, 1, 0, 0);
    folder->AddInt("AttackChanceFrame", &mAttackChanceFrame, 0, 500, 1, 0, 0);
    folder->AddFloat("AttackDistance", &mAttackDistance, 0.0f, 500.0f, 1.0f, 0, 0);
    folder->AddFloat("BackstepDisRate", &mBackstepDisRate, 0.0f, 500.0f, 0.1f, 0, 0);
    folder->AddFloat("HP", &mStatus.mHP, 0.0f, 50000.0f, 1.0f, 0, 0);
}

int EnemyTasha::GetAttackedSpecialType(CharaTask* attacker) {
    bool enable = true;
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
        case CTRL_SUB_KNOCKDOWN:
        case CTRL_SUB_GET_UP:
        case CTRL_SUB_REVIVAL:
        case CTRL_SUB_APPEAR:
        case CTRL_SUB_APPEAR_END:
        case CTRL_SUB_FALL_DEAD:
        case CTRL_SUB_THROWN:
        case CTRL_SUB_JUMP_AT:
        case CTRL_SUB_GRAPPLE:
        case CTRL_SUB_GRAPPLED:
        case CTRL_SUB_GRAPPLE_THROWN:
        case CTRL_SUB_GRAPPLED_THROW:
        case CTRL_SUB_DAMAGE_LAST_ONE:
            enable = false;
            break;
        }
    }
    if (mStance == STANCE_HASTE) {
        enable = false;
    }
    if (enable) {
        int damage = CalcDamage(db::GetSkill(db::SKILL_ID_MELEE), attacker->GetStatus(), &mStatus, 0x80,
                                &Battle::gNullFactor);
        if (mStatus.mHP - damage <= 0.0f) {
            return 10;
        }
    }
    return 0;
}

void EnemyTasha::StartAttackedSpecialType(int type, CharaTask* attacker) {
    atn::Vector3 direction = mPosition - attacker->GetPosition();
    direction.y = 0.0f;
    direction.Normalize();
    switch (type) {
    case 9:
    case 10:
    case ATTACKED_SPECIAL_THROWN_AWAY:
    case 12:
        SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlDamageLastOne(this, direction, type));
        mActionMode = ACTION_MODE_IDLE;
        break;
    }
}

