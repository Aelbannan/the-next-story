#include "Em312DarkServant.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Em006DarkMaster.h"
#include "EnemyManager.h"
#include "GimmickCommon.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

Em312DarkServant::Em312DarkServant(atn::Task* parent, const gs::NpcSetPoint* point)
    : SpecialEnemyBase(parent, point), mMaster(0), mVisible(1), mAttackCount(0), mDamageCount(0), mMoveRadius(50.0f),
      mAttackLength(40.0f), mBreathIntervalInit(900), mBreathInterval(1200), mAttackCountMax(3), mDamageCountMax(3) {
    // Both literals are followed by a second zero in the string pool (0x807490C7, 0x807490F3).
    char name[0x100];
    char path[0x100];
    if (GetDbName(name, point->mUserData)) {
        sprintf(path, "/database/chara/special/%s\0", name);
    } else {
        sprintf(path, "/database/chara/special/db_em312_00_00.csv\0");
    }
    mDbFile.LoadRequest(path);
    mBs007aEfp.LoadRequest("/effect/ef_bs007a.efp");
    mBs027aEfp.LoadRequest("/effect/ef_bs027a.efp");

    mAttackParams[0].mSkillId = db::SKILL_ID_DARK_SERVANT_VERTICAL_SLASH;
    mAttackParams[0].mCoolTime = 240;
    mAttackParams[1].mSkillId = db::SKILL_ID_DARK_SERVANT_HORIZONTAL_SLASH;
    mAttackParams[1].mCoolTime = 120;
    mAttackParams[2].mSkillId = db::SKILL_ID_DARK_SERVANT_ATTACK_ALL;
    mAttackParams[2].mCoolTime = 0;
    mAttackParams[3].mSkillId = db::SKILL_ID_DARK_SERVANT_BREATH;
    mAttackParams[3].mCoolTime = 0;

    mAttackMotions[0].mMotionNo = MOTION_ID::CH_SK01A;
    mAttackMotions[0].mHitFrame = 54.0f;
    mAttackMotions[0].mHitId = -1;
    mAttackMotions[0].mTurnType = AttackMotion::TURN_START;
    mAttackMotions[1].mMotionNo = MOTION_ID::CH_SK02A;
    mAttackMotions[1].mHitFrame = 52.0f;
    mAttackMotions[1].mHitId = -1;
    mAttackMotions[1].mTurnType = AttackMotion::TURN_UNTIL_HIT;
    mAttackMotions[2].mMotionNo = MOTION_ID::CH_SK03A;
    mAttackMotions[2].mHitFrame = 15.0f;
    mAttackMotions[2].mHitId = -1;
    mAttackMotions[2].mTurnType = AttackMotion::TURN_START;
    mAttackMotions[3].mMotionNo = MOTION_ID::CH_SK04A;
    mAttackMotions[3].mHitFrame = 38.0f;
    mAttackMotions[3].mHitId = -1;
    mAttackMotions[3].mTurnType = AttackMotion::TURN_START;
}

Em312DarkServant::~Em312DarkServant() {}

bool Em312DarkServant::Query() {
    if (IsLoading()) {
        return false;
    }
    if (mGimmick != 0 && !mGimmick->IsQueriedTask()) {
        return false;
    }
    if (mDbFile.IsLoading()) {
        return false;
    }
    if (mBs007aEfp.IsLoading() || mBs027aEfp.IsLoading()) {
        return false;
    }
    unsigned int size = mDbFile.GetSize();
    ReadParameter(mDbFile.GetBuffer(), size);
    mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
    mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
    mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_DIZZY;
    mStatus.mImmuneCondition |= CharaStatus::COND_BETOBETO;
    mStatus.mImmuneCondition |= CharaStatus::COND_GATHERING_SLOW;
    mStatus.mImmuneCondition |= CharaStatus::COND_SLIP;
    if (mGimmick != 0) {
        mGimmick->SetTaskPause(0);
        mGimmick->FreezeTask();
    }
    const char* master = strstr(mSetPoint->mUserData, "master=");
    if (master != 0) {
        EnemyManager* manager = EnemyManager::instance_;
        if (manager != 0) {
            EnemyTask* enemy = manager->FindByScriptId(atoi(master + 7));
            if (enemy->GetSpecialType() == TYPE_EM006) {
                mMaster = static_cast<Em006DarkMaster*>(enemy);
            }
        }
    }
    StartIdle();
    return true;
}

void Em312DarkServant::ReadParameter(const char* text, unsigned int size) {
    atn::Csv csv(text, size);
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "MoveRadius") == 0) {
            mMoveRadius = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "AttackLength") == 0) {
            mAttackLength = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "BreathIntervalInit") == 0) {
            mBreathIntervalInit = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "BreathInterval") == 0) {
            mBreathInterval = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackCountMax") == 0) {
            mAttackCountMax = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "DamageCountMax") == 0) {
            mDamageCountMax = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "VertSkillId") == 0) {
            mAttackParams[0].mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "VertIntervalFrame") == 0) {
            mAttackParams[0].mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HorzSkillId") == 0) {
            mAttackParams[1].mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "HorzIntervalFrame") == 0) {
            mAttackParams[1].mCoolTime = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "AttackAllSkillId") == 0) {
            mAttackParams[2].mSkillId = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "BreathSkillId") == 0) {
            mAttackParams[3].mSkillId = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Em312DarkServant::Execute() {
    if (!mRemote || !IsLiving()) {
        UpdateActionMode();
    }
    UpdateStatus();
    if (!IsPausedTask() && !mInactive) {
        Update();
    }
}

void Em312DarkServant::Draw() {
    if (mVisible != 0) {
        DrawRegister();
    }
}

int Em312DarkServant::PreDamaged(AttackInfo& info) {
    switch (mActionMode) {
        case ACTION_MODE_ATTACK_VERT:
        case ACTION_MODE_ATTACK_HORZ:
        case ACTION_MODE_ATTACK_ALL:
            info.mForce *= 0.0f;
            break;
        case ACTION_MODE_BREATH:
            if (mAction.mTimer >= 25) {
                info.mForce *= 0.0f;
                break;
            }
            // fall through
        default:
            if (info.mForce.GetSquareLength() > 0.2f) {
                info.mForce.Normalize();
                info.mForce *= 0.2f;
            }
            break;
    }
    return mVisible;
}

void Em312DarkServant::DamagedSub(AttackInfo& info) {
    if (IsDead()) {
        SetActionMode(ACTION_MODE_DEAD);
        return;
    }
    if (info.mKind != AttackInfo::KIND_BULLET) {
        mDamageCount++;
    }
    if (mStatus.CheckCondition(CharaStatus::COND_DIZZY)) {
        mDamageCount = mDamageCountMax;
    }
    if (IsDamageCountMax()) {
        StartDownMode();
    } else if (mActionMode == ACTION_MODE_BREATH && mAction.mTimer < 25) {
        SetActionMode(ACTION_MODE_IDLE);
    }
}

bool Em312DarkServant::IsDamageCountMax() const { return mDamageCount >= mDamageCountMax; }

void Em312DarkServant::StartDownMode() {
    mDamageCount = mDamageCountMax;
    if (mActionMode != ACTION_MODE_DOWN) {
        SetActionMode(ACTION_MODE_DOWN);
        StopBreathEffect();
        if (!mStatus.CheckCondition(CharaStatus::COND_DIZZY)) {
            mStatus.SetCondition(CharaStatus::COND_DIZZY, 0);
        }
    }
}

void Em312DarkServant::RecoverFromDown() {
    mDamageCount = 0;
    if (mStatus.CheckCondition(CharaStatus::COND_DIZZY)) {
        mStatus.SetConditionChange(CharaStatus::COND_DIZZY, 0, 1, 0, 0, 0, 1);
    }
    if (mVisible != 0 && IsUntargetable()) {
        mShowHateLine = 1;
        mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
    }
}

void Em312DarkServant::ClearAttackCounts() {
    if (mAttackCount != 0) {
        mAttackCount = 0;
        if (mMaster != 0) {
            atn::static_vector<Em312DarkServant*, 8>& servants = mMaster->GetServants();
            for (unsigned int i = 0; i < servants.size(); i++) {
                servants[i]->ClearAttackCounts();
            }
        }
    }
}

void Em312DarkServant::StartIdle() {
    SetControlMode(CONTROL_MODE_AI);
    SetActionMode(ACTION_MODE_IDLE);
    mBreathIntervalTimer = mBreathIntervalInit;
}

void Em312DarkServant::SetActionMode(int mode) {
    if (mRemote) {
        return;
    }
    int prevMode = mActionMode;
    mAction.Clear();
    mActionMode = mode;
    switch (mode) {
        case ACTION_MODE_IDLE:
            mAction.mEnableControlMotion = 1;
            break;
        case ACTION_MODE_MOVE_AROUND:
            mAction.mEnableControlMotion = 1;
            break;
        case ACTION_MODE_APPROACH:
            mAIData.mPointMove.SetTarget(mAIData.mTarget, mPosition, 0);
            mAIData.mPointMove.Start();
            mAction.mEnableControlMotion = 1;
            break;
        case ACTION_MODE_ATTACK_VERT:
        case ACTION_MODE_ATTACK_HORZ:
        case ACTION_MODE_ATTACK_ALL:
        case ACTION_MODE_BREATH:
            PlayMotion(mAttackMotions[mode - ACTION_MODE_ATTACK_VERT].mMotionNo, 1.0f, 0.0f, 0, 1);
            mAttackParams[mActionMode - ACTION_MODE_ATTACK_VERT].mCoolTimer =
                mAttackParams[mActionMode - ACTION_MODE_ATTACK_VERT].mCoolTime;
            if (mActionMode == ACTION_MODE_ATTACK_ALL) {
                ClearAttackCounts();
            } else {
                if (mActionMode == ACTION_MODE_BREATH) {
                    mBreathIntervalTimer = mBreathInterval;
                }
                if (mVisible != 0) {
                    mAttackCount++;
                }
            }
            mAction.mEnableControlMotion = 0;
            break;
        case ACTION_MODE_DOWN:
            PlayMotion(MOTION_ID::CH_DMA09A, 1.0f, 0.0f, 0, 1);
            mAction.mEnableControlMotion = 0;
            if (mVisible != 0 && !IsUntargetable()) {
                mShowHateLine = 0;
                mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
            }
            break;
        case ACTION_MODE_DEAD:
            if (IsDead() &&
                prevMode != ACTION_MODE_DEAD) {
                SetDead();
            }
            mAction.mEnableControlMotion = 0;
            StopBreathEffect();
            break;
    }
    if (prevMode != ACTION_MODE_MOVE_AROUND && mActionMode == ACTION_MODE_MOVE_AROUND) {
        mLookTarget = mAIData.mTarget;
    } else if (prevMode == ACTION_MODE_MOVE_AROUND && mActionMode != ACTION_MODE_MOVE_AROUND) {
        mLookTarget = 0;
    }
}

void Em312DarkServant::UpdateActionMode() {
    mAction.mTimer++;
    if (IsLiving()) {
        for (int i = 0; i < 4; i++) {
            if (mAttackParams[i].mCoolTimer > 0) {
                mAttackParams[i].mCoolTimer--;
            }
        }
        if (mVisible != 0 && mBreathIntervalTimer > 0) {
            mBreathIntervalTimer--;
        }
        UpdateVisible();
        if (mVisible == 0 && atn::EffectManager::instance_->GroupCheck(this, 0) == 0) {
            atn::eff::nbEffGroup(this, 0);
            float scale = 0.75f + RANDOM_RATE();
            atn::EffectManager::instance_->PlayEfp(
                mBs007aEfp, &mModel,
                atn::Vector3(0.0f, -(0.5f * mCollisionHeight * RANDOM_RATE()), 0.0f),
                atn::constant::VEC3_ZERO, scale);
        }
        if (mActionMode != ACTION_MODE_ATTACK_VERT && mVisible == 0 && mMaster != 0) {
            mAIData.mPrevTarget = mAIData.mTarget = mMaster->GetAIData()->mTarget;
        }
        if (mMaster != 0 && mMaster->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            SetActionMode(ACTION_MODE_DEAD);
        }
    }
    if (IsLiving() && mActionMode != ACTION_MODE_IDLE && mActionMode != ACTION_MODE_ATTACK_ALL) {
        if (!CanFight()) {
            SetActionMode(ACTION_MODE_IDLE);
        } else if (mAIData.mTarget != mAIData.mPrevTarget) {
            SetActionMode(ACTION_MODE_IDLE);
        }
    }
    switch (mActionMode) {
        case ACTION_MODE_IDLE:
            if (mCtrlMode == CONTROL_MODE_AI && CanFight()) {
                if (mDamageCount >= mDamageCountMax) {
                    SetActionMode(ACTION_MODE_DOWN);
                } else if (mMaster != 0 &&
                           (mMaster->GetStatus()->GetMaxHP() > 0
                                ? mMaster->GetStatus()->mHP / mMaster->GetStatus()->GetMaxHP()
                                : 0.0f) < 0.5f) {
                    SetActionMode(ACTION_MODE_MOVE_AROUND);
                } else {
                    SetActionMode(ACTION_MODE_APPROACH);
                }
            }
            UpdateAction();
            break;
        case ACTION_MODE_MOVE_AROUND: {
            if (mDamageCount >= mDamageCountMax) {
                SetActionMode(ACTION_MODE_DOWN);
                break;
            }
            atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
            if (mAction.mIsEnd || mAction.mState == 0 || difference.GetSquareLength() < mAttackLength * mAttackLength) {
                if (mBreathIntervalTimer <= 0 &&
                    !mStatus.IsSilence()) {
                    SetActionMode(ACTION_MODE_BREATH);
                } else if (mAttackCount >= mAttackCountMax && mVisible != 0) {
                    SetActionMode(ACTION_MODE_ATTACK_ALL);
                } else if (CountEnemiesInRange(mAttackLength) >= 2 && mAttackParams[1].mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_HORZ);
                } else if (mAttackParams[0].mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_VERT);
                }
            }
            UpdateAction();
            break;
        }
        case ACTION_MODE_APPROACH: {
            if (mDamageCount >= mDamageCountMax) {
                SetActionMode(ACTION_MODE_DOWN);
                break;
            }
            atn::Vector3 difference = mAIData.mTarget->GetPosition() - mPosition;
            if (mAction.mIsEnd || difference.GetSquareLength() < mAttackLength * mAttackLength) {
                if (mBreathIntervalTimer <= 0 &&
                    !mStatus.IsSilence()) {
                    SetActionMode(ACTION_MODE_BREATH);
                } else if (mAttackCount >= mAttackCountMax && mVisible != 0) {
                    SetActionMode(ACTION_MODE_ATTACK_ALL);
                } else if (CountEnemiesInRange(mAttackLength) >= 2 && mAttackParams[1].mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_HORZ);
                } else if (mAttackParams[0].mCoolTimer <= 0) {
                    SetActionMode(ACTION_MODE_ATTACK_VERT);
                }
            } else if (mMaster != 0 &&
                       (mMaster->GetStatus()->GetMaxHP() > 0
                            ? mMaster->GetStatus()->mHP / mMaster->GetStatus()->GetMaxHP()
                            : 0.0f) < 0.5f) {
                atn::Vector3 toMaster = mMaster->GetPosition() - mPosition;
                if (toMaster.GetSquareLength() > mMoveRadius * mMoveRadius) {
                    SetActionMode(ACTION_MODE_MOVE_AROUND);
                }
            }
            UpdateAction();
            break;
        }
        case ACTION_MODE_ATTACK_VERT:
        case ACTION_MODE_ATTACK_HORZ:
        case ACTION_MODE_ATTACK_ALL:
        case ACTION_MODE_BREATH:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_IDLE);
            }
            UpdateAction();
            break;
        case ACTION_MODE_DOWN:
            if (mAction.mIsEnd) {
                SetActionMode(ACTION_MODE_IDLE);
            }
            UpdateAction();
            break;
        case ACTION_MODE_DEAD:
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mInactive = 1;
            UpdateDeadTime();
            break;
        default:
            SetActionMode(ACTION_MODE_IDLE);
            break;
    }
}

// The servant is visible while the leader attracts the hate or from frame 36 of its attack on all.
void Em312DarkServant::UpdateVisible() {
    int visible = 0;
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0) {
        visible = player->GetAttractHate();
    }
    if (!visible && mAttackMotions[2].mMotionNo == mModel.GetMotionNo(0) &&
        mModel.GetMotionFrame(0) >= 36.0f) {
        visible = 1;
    }
    if (visible && mVisible == 0) {
        mVisible = 1;
        if (mActionMode != ACTION_MODE_DOWN) {
            mShowHateLine = 1;
            mCharaFlags &= ~CHARA_FLAG_UNTARGETABLE;
        }
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mBs007aEfp, &mModel, 1.0f);
        atn::SE::Play("SE_DG020_008", mPosition, 1.0f, 0, -1);
    } else if (!visible && mVisible != 0) {
        mVisible = 0;
        mShowHateLine = 0;
        mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
        if (mActionMode == ACTION_MODE_ATTACK_ALL && mModel.GetMotionFrame(0) < 36.0f) {
            SetActionMode(ACTION_MODE_IDLE);
        }
        StopBreathEffect();
    }
}

void Em312DarkServant::UpdateAction() {
    float distance = 0.0f;
    float moveRate = 1.0f;
    atn::Vector3 rotation(mRotation);
    int isLockMove = 0;
    if (mCtrlMode == CONTROL_MODE_AI) {
        switch (mActionMode) {
            case ACTION_MODE_IDLE:
                mAction.mIsEnd = 1;
                break;
            case ACTION_MODE_MOVE_AROUND: {
                // Stays between the master and the target.
                isLockMove = 1;
                float nearRadius = 0.8f * mMoveRadius;
                float farRadius = 1.2f * mMoveRadius;
                if (mAction.mState == 0) {
                    atn::Vector3 direction;
                    if (mAIData.mTarget != 0) {
                        direction = mAIData.mTarget->GetPosition() - mMaster->GetPosition();
                    } else {
                        direction = mPosition - mMaster->GetPosition();
                    }
                    float length = direction.GetLength();
                    if (length > 0.0f) {
                        direction.Normalize();
                    }
                    float radius = length / 2.0f;
                    if (radius > nearRadius) {
                        radius = nearRadius;
                    }
                    atn::Vector3 destination = mMaster->GetPosition() + direction * radius;
                    destination.y = mPosition.y;
                    atn::Vector3 move = destination - mPosition;
                    distance = move.GetLength();
                    if (distance > 0.0f) {
                        move.Normalize();
                    }
                    if (distance < 0.1f) {
                        distance = 0.0f;
                        rotation = mRotation;
                    } else if (distance < 10.0f) {
                        distance = 0.0f;
                        rotation = atn::GetRotationFromDirection(move);
                    } else if (distance < 40.0f) {
                        rotation = atn::GetRotationFromDirection(move);
                    } else if (distance < 70.0f) {
                        rotation = atn::GetRotationFromDirection(move);
                        moveRate = 3.0f;
                    } else {
                        mAction.mState = 1;
                        mAIData.mPointMove.SetTarget(mMaster, mPosition, 0);
                        mAIData.mPointMove.Start();
                    }
                } else if (mAction.mState == 1) {
                    mAIData.mPointMove.Update();
                    atn::Vector3 move(mAIData.mPointMove.GetMoveVector());
                    if (move.GetSquareLength() > 0.0f) {
                        distance = move.GetLength();
                        move.Normalize();
                        rotation = atn::GetRotationFromDirection(move);
                    }
                    if (mAIData.mPointMove.IsStopped() ||
                        (mPosition - mAIData.mDestPosition).GetSquareLength() < farRadius * farRadius) {
                        mAction.mState = 0;
                    }
                    moveRate = 1.5f;
                }
                if (mMaster == 0 || !mMaster->IsLiving()) {
                    mAction.mState = -1;
                    mAction.mIsEnd = 1;
                }
                break;
            }
            case ACTION_MODE_APPROACH: {
                mAIData.mPointMove.Update();
                atn::Vector3 move(mAIData.mPointMove.GetMoveVector());
                distance = move.GetLength();
                if (distance > 0.0001f) {
                    rotation = atn::GetRotationFromDirection(move.GetNormalize());
                }
                if (mAIData.mPointMove.IsStopped()) {
                    mAction.mIsEnd = 1;
                }
                break;
            }
            case ACTION_MODE_ATTACK_VERT:
            case ACTION_MODE_ATTACK_HORZ:
            case ACTION_MODE_BREATH:
                if (mAIData.mTarget != 0) {
                    float frame = mModel.GetMotionFrame(0);
                    const AttackParam& attack = mAttackParams[mActionMode - ACTION_MODE_ATTACK_VERT];
                    const AttackMotion& motion = mAttackMotions[mActionMode - ACTION_MODE_ATTACK_VERT];
                    atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                        direction.Normalize();
                    }
                    if (motion.mTurnType == AttackMotion::TURN_ALWAYS || mAction.mTimer < 15) {
                        rotation = atn::GetRotationFromDirection(direction);
                    }
                    if (mAction.mState == 0) {
                        if (motion.mTurnType == AttackMotion::TURN_UNTIL_HIT) {
                            rotation = atn::GetRotationFromDirection(direction);
                        }
                        if (frame >= motion.mHitFrame) {
                            int hitId = motion.mHitId >= 0 ? motion.mHitId
                                                                    : BattleTask::Order()->GetHitId();
                            const db::Skill* skill = db::GetSkill(attack.mSkillId);
                            BattleTask::Order()->Attack(this, skill, hitId, 0.0f, 30, -1);
                            mAction.mState++;
                        }
                    } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                        mAction.mIsEnd = 1;
                    }
                } else {
                    mAction.mIsEnd = 1;
                }
                break;
            case ACTION_MODE_ATTACK_ALL: {
                float frame = mModel.GetMotionFrame(0);
                const AttackParam& attack = mAttackParams[mActionMode - ACTION_MODE_ATTACK_VERT];
                const AttackMotion& motion = mAttackMotions[mActionMode - ACTION_MODE_ATTACK_VERT];
                atn::Vector3 direction;
                if (mAIData.mTarget != 0) {
                    // BUG: the difference is dropped, the vector stays unset (0x8030FAEC).
                    mAIData.mTarget->GetPosition() - mPosition;
                    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                        direction.Normalize();
                    }
                } else {
                    direction = GetDirection();
                }
                if (motion.mTurnType == AttackMotion::TURN_ALWAYS || mAction.mTimer < 15) {
                    rotation = atn::GetRotationFromDirection(direction);
                }
                if (mAction.mState == 0) {
                    if (motion.mTurnType == AttackMotion::TURN_UNTIL_HIT) {
                        rotation = atn::GetRotationFromDirection(direction);
                    }
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mAction.mState++;
                        mModel.SetMotion(0, MOTION_ID::CH_SK03B, 0.0f, 1, 0, 0.1f, 1);
                        StartBreathEffect();
                    }
                } else if (mAction.mState == 1) {
                    if (motion.mTurnType == AttackMotion::TURN_UNTIL_HIT) {
                        rotation = atn::GetRotationFromDirection(direction);
                    }
                    mAction.mBreathTimer++;
                    if (mAction.mBreathTimer >= 60) {
                        mAction.mState++;
                        mModel.SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 0, 0, 0.1f, 1);
                        StopBreathEffect();
                    }
                } else if (mAction.mState == 2) {
                    if (motion.mTurnType == AttackMotion::TURN_UNTIL_HIT) {
                        rotation = atn::GetRotationFromDirection(direction);
                    }
                    if (frame >= motion.mHitFrame) {
                        int hitId = motion.mHitId >= 0 ? motion.mHitId
                                                                : BattleTask::Order()->GetHitId();
                        const db::Skill* skill = db::GetSkill(attack.mSkillId);
                        BattleTask::Order()->Attack(this, skill, hitId, 0.0f, 30, -1);
                        mAction.mState++;
                    }
                } else if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    mAction.mIsEnd = 1;
                }
                break;
            }
            case ACTION_MODE_DOWN: {
                float frame = mModel.GetMotionFrame(0);
                if (mAction.mState == 0) {
                    if (frame >= mModel.GetMotionEndFrame(0)) {
                        mAction.mState++;
                        mModel.SetMotion(0, MOTION_ID::CH_DMA09B, 0.0f, 1, 0, 0.1f, 1);
                    }
                } else if (mAction.mState == 1) {
                    if (!IsDamageCountMax()) {
                        mAction.mState++;
                        mModel.SetMotion(0, MOTION_ID::CH_DMA09C, 0.0f, 0, 1, 0.1f, 1);
                    }
                } else if (frame >= mModel.GetMotionEndFrame(0)) {
                    mAction.mState++;
                    mAction.mIsEnd = 1;
                }
                break;
            }
        }
    } else {
        UpdateAutoMove();
        return;
    }
    if (isLockMove && GetLookTarget() != 0) {
        MoveLockOn(distance, rotation, mMoveSpeed * moveRate);
    } else {
        MoveWithTurn(distance, rotation, mMoveSpeed * moveRate, 0);
    }
}

int Em312DarkServant::CountEnemiesInRange(float radius) {
    int count = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (!IsSameSide(player, 1)) {
            atn::Vector3 difference = player->GetPosition() - mPosition;
            if (difference.GetSquareLength() < radius * radius) {
                count++;
            }
        }
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (!IsSameSide(enemy, 1)) {
            atn::Vector3 difference = enemy->GetPosition() - mPosition;
            if (difference.GetSquareLength() < radius * radius) {
                count++;
            }
        }
    }
    return count;
}

void Em312DarkServant::StartBreathEffect() {
    atn::eff::nbEffGroup(this, 1);
    atn::EffectManager::instance_->PlayEfp(mBs027aEfp, &mModel, 1.0f);
}

void Em312DarkServant::StopBreathEffect() { atn::EffectManager::instance_->GroupClear(this, 1, 1); }

void Em312DarkServant::SetMindows(atn::MindowsFolder* folder) {
    char name[0x100];
    sprintf(name, "Em312 DarkServant[%d]\0", mScriptID);
    atn::MindowsFolder* root = mMindowsFolder.CreateFolder(folder, name);
    AddTransformMindows(root);
    root->AddFloat("MoveRadius", &mMoveRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
    root->AddFloat("AttackLength", &mAttackLength, 0.0f, 9999.0f, 1.0f, 0, 0);
    root->AddInt("BreathIntervalInit", &mBreathIntervalInit, 0, 9999, 1, 0, 0);
    root->AddInt("BreathInterval", &mBreathInterval, 0, 9999, 1, 0, 0);
    root->AddInt("AttackCountMax", &mAttackCountMax, 0, 9999, 1, 0, 0);
    root->AddInt("DamageCountMax", &mDamageCountMax, 0, 9999, 1, 0, 0);
    atn::MindowsFolder* attack = root->AddFolder("VertAttack");
    attack->AddInt("SkillId", &mAttackParams[0].mSkillId, 0, 99999, 1, 0, 0);
    attack->AddInt("CoolTime", &mAttackParams[0].mCoolTime, 0, 99999, 1, 0, 0);
    attack = root->AddFolder("HorzAttack");
    attack->AddInt("SkillId", &mAttackParams[1].mSkillId, 0, 99999, 1, 0, 0);
    attack->AddInt("CoolTime", &mAttackParams[1].mCoolTime, 0, 99999, 1, 0, 0);
    attack = root->AddFolder("AllAttack");
    attack->AddInt("SkillId", &mAttackParams[2].mSkillId, 0, 99999, 1, 0, 0);
    attack = root->AddFolder("BreathAttack");
    attack->AddInt("SkillId", &mAttackParams[3].mSkillId, 0, 99999, 1, 0, 0);
}
