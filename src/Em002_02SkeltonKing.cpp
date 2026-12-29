#include "Em002_02SkeltonKing.h"

#include "EnemyManager.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/MatrixUtil.h"
#include "chr/ControlStickByQuark.h"
#include "db/Database.h"
#include "gs/NpcSetPoint.h"

// Lets go of the enemy that was going to be thrown.
static inline void ReleaseSkelton(CharaTask*& skelton) {
    if (skelton != 0) {
        skelton->SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrownBreakSkelton(skelton));
        skelton = 0;
    }
}

Em002_02SkeltonKing::Em002_02SkeltonKing(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mThrowEnemy(0), mUnreachedEnemy(0), mApproachTimer(0) {
    mCharaFlags |= CHARA_FLAG_NO_ATTRACT_HATE;
}

bool Em002_02SkeltonKing::Query() {
    if (EnemyTask::Query()) {
        mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
        mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
        mStatus.mImmuneCondition |= CharaStatus::COND_SLEEP;
        mStatus.mImmuneCondition |= CharaStatus::COND_STONE;
        const atn::Matrix3x4* node = mModel.GetNodeMatrix("neck");
        atn::Vector3 position = node != 0 ? node->GetTranslation() : atn::constant::VEC3_ZERO;
        mKingColliSphere.Set(position, 5.0f);
        mKingColliSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mKingColliSphere.SetFlags(atn::ColliBase::FLAG_CHARA);
        mKingColliSphere.SetOwner(this);
        mCharaFlags |= CHARA_FLAG_NO_SLIP;
        return true;
    }
    return false;
}

void Em002_02SkeltonKing::Execute() {
    mKingColliSphere.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    if (!IsDead()) {
        mKingColliSphere.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    switch (mActionMode) {
    case ACTION_MODE_APPROACH_ENEMY:
        UpdateApproachEnemy();
        Update();
        UpdateStatus();
        break;
    case ACTION_MODE_THROW_ENEMY:
        UpdateThrowEnemy();
        Update();
        UpdateStatus();
        break;
    default: {
        bool update = true;
        if (mAIData.mBattleMode == 1 && mCtrlMode == CONTROL_MODE_AI && mAIData.mTarget != 0) {
            atn::Vector3 toTarget = mAIData.mTarget->GetPosition() - mPosition;
            if (toTarget.GetSquareLength() > 400.0f) {
                mThrowEnemy = FindEnemyToThrow();
                if (mThrowEnemy != 0) {
                    atn::Vector3 toSkelton = mThrowEnemy->GetPosition() - mPosition;
                    float squareLength = toSkelton.GetSquareLength();
                    if (squareLength < toTarget.GetSquareLength()) {
                        mActionMode = ACTION_MODE_APPROACH_ENEMY;
                        MoveToChara(mThrowEnemy, -1.0f, 0);
                        mApproachTimer = 0;
                        mUnreachedEnemy = 0;
                        Update();
                        UpdateStatus();
                        update = false;
                    }
                }
            }
        }
        if (update) {
            ReleaseSkelton(mThrowEnemy);
            ExecuteChara();
        }
        break;
    }
    }
}

CharaTask* Em002_02SkeltonKing::FindEnemyToThrow() {
    float nearestSquareLength = 1.0e16f;
    CharaTask* nearest = 0;
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsLiving() && enemy != this &&
            !enemy->GetStatus()->CheckCondition(CharaStatus::COND_STONE) &&
            mUnreachedEnemy != enemy &&
            enemy->GetCtrlMode() == CONTROL_MODE_AI) {
            atn::Vector3 diff = enemy->GetPosition() - mPosition;
            float squareLength = diff.GetSquareLength();
            if (nearest == 0 || squareLength < nearestSquareLength) {
                nearest = enemy;
                nearestSquareLength = squareLength;
            }
        }
    }
    return nearest;
}

void Em002_02SkeltonKing::UpdateApproachEnemy() {
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE && mThrowEnemy != 0 && mThrowEnemy->IsLiving() && mApproachTimer < 300) {
        atn::Vector3 diff = mThrowEnemy->GetPosition() - mPosition;
        if (diff.GetSquareLength() < 1225.0f) {
            mActionMode = ACTION_MODE_THROW_ENEMY;
            mModel.SetMotion(0, MOTION_ID::CH_THC00, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mApproachTimer++;
            ControlAction();
        }
    } else {
        if (mApproachTimer >= 300) {
            mUnreachedEnemy = mThrowEnemy;
        }
        mActionMode = ACTION_MODE_NORMAL;
        ResetControl(0, 0, 0);
        ReleaseSkelton(mThrowEnemy);
    }
}

void Em002_02SkeltonKing::UpdateThrowEnemy() {
    if (mModel.GetMotionNo(0) == MOTION_ID::CH_THC00) {
        if (mThrowEnemy == 0) {
            mActionMode = ACTION_MODE_NORMAL;
            ResetControl(0, 0, 0);
            ReleaseSkelton(mThrowEnemy);
        } else if (mThrowEnemy->GetCtrlMode() != CONTROL_MODE_PROGRAM ||
                   mThrowEnemy->GetCtrlModeSub() != CTRL_SUB_THROWN) {
            if (mModel.GetMotionFrame(0) >= 15.0f) {
                if (mThrowEnemy->IsLiving()) {
                    mThrowEnemy->SetProgramControl(
                        new (MEMORY_TAG_3, "", "", 0) chr::ControlCaughtSkelton(mThrowEnemy, this));
                } else {
                    mThrowEnemy = 0;
                    mActionMode = ACTION_MODE_NORMAL;
                    ResetControl(0, 0, 0);
                }
            }
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_THC03, 0.0f, 0, 0, 0.1f, 1);
        }
    } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_THC03) {
        if (mAIData.mTarget != 0) {
            atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
            direction.y = 0.0f;
            mRotation = atn::GetRotationFromDirection(direction);
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_THC04, 0.0f, 0, 0, 0.1f, 1);
        }
    } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_THC04) {
        if (mModel.GetMotionFrame(0) >= 10.0f && mThrowEnemy != 0) {
            atn::Vector3 target =
                mAIData.mTarget != 0 ? mAIData.mTarget->GetPosition() : mPosition + GetDirection() * 10.0f;
            target.y += 4.0f;
            if (mThrowEnemy != 0) {
                mThrowEnemy->SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlThrownSkelton(
                    mThrowEnemy, target, db::GetSkill(db::SKILL_ID_SKELETON_THROW)));
                mThrowEnemy = 0;
                if (GameTask::instance_->GetLocalFlag(230) == 0) {
                    GameTask::instance_->SetLocalFlag(230, 1);
                }
            }
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mActionMode = ACTION_MODE_NORMAL;
            ResetControl(0, 0, 0);
        }
    } else {
        mActionMode = ACTION_MODE_NORMAL;
        ResetControl(0, 0, 0);
        ReleaseSkelton(mThrowEnemy);
    }
}

void Em002_02SkeltonKing::Damaged(AttackInfo& info, int unused) {
    atn::Vector3 knockBack = info.mForce;
    info.mForce *= 0.0f;
    ApplyDamage(info);
    DamagedSub(info);
    if (IsDead()) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM || mCtrlModeSub != CTRL_SUB_KNOCKDOWN) {
            StartKnockdown(knockBack, -1, 0);
        }
        SetDead();
        ReleaseSkelton(mThrowEnemy);
    }
}

void Em002_02SkeltonKing::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    mColliSphere.mCenter = mPosition + mColliOffset;
    mColliSphere.mCenter.y += mColliSphere.mRadius;
    const atn::Matrix3x4* leftLeg = mModel.GetNodeMatrix("leftleg");
    const atn::Matrix3x4* rightLeg = mModel.GetNodeMatrix("rightleg");
    atn::Vector3 start;
    atn::Vector3 end;
    start = (leftLeg->GetTranslation() + rightLeg->GetTranslation()) * 0.5f;
    const atn::Matrix3x4* neck = mModel.GetNodeMatrix("neck");
    end = neck->GetTranslation();
    end.y -= 10.0f;
    mColliCapsule.Set(start, end, mColliSphere.mRadius);
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_UPRIGHT);
    atn::Vector3 position = neck != 0 ? neck->GetTranslation() : end;
    mKingColliSphere.Set(position, 4.8f);
}

Em002_02SkeltonKing::~Em002_02SkeltonKing() {}
