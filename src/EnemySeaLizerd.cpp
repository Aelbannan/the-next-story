#include "EnemySeaLizerd.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

inline void EnemySeaLizerd::FinishAction() {
    mActionMode = ACTION_MODE_NORMAL;
    ClearAiAction(0, 1, 1, 1);
    ResetControl(0, 0, 0);
}

EnemySeaLizerd::EnemySeaLizerd(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mThrowTimer(0), mThrowWaitTime(120), mThrowTarget(0), mDamageCount(0),
      mSwimDamageCount(2), mActionWaitTimer(0), mThrown(0), mThrowSkillId(0), mJumpEnd(0.0f, 0.0f, 0.0f),
      mAppearSkillId(0) {
    Event::String path("/database/chara/special/db_em_sea_lizerd.csv");
    const char* name = strstr(point->mUserData, "db_name=");
    if (name != 0) {
        path = name + 8;
        path = "/database/chara/special/" + path;
    }
    mParamFile.LoadRequest(path.c_str());
    mModel.LoadMotion(MOTION_ID::CH_SK01A, "em000_apa00a_00.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK01B, "em000_apa00b_00.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK02A, "em000_skd03_01.motion");
    mUseMotionCallback = 1;
}

bool EnemySeaLizerd::Query() {
    if (mParamFile.IsLoading()) {
        return false;
    }
    if (EnemyTask::Query()) {
        ReadParameter();
        mThrowTimer = mThrowWaitTime / 2;
        mUseAttackedSpecial = 1;
        mCharaFlags |= CHARA_FLAG_SURVIVE_WATER;
        mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
        return true;
    }
    return false;
}

void EnemySeaLizerd::ReadParameter() {
    unsigned int size = mParamFile.GetSize();
    atn::Csv csv(mParamFile.GetBuffer(), size);
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            if (strcmp(cell, "ThrowWaitTime") == 0) {
                mThrowWaitTime = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "SwimDamageCount") == 0) {
                mSwimDamageCount = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "ThrowSkillId") == 0) {
                mThrowSkillId = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "AppearSkillId") == 0) {
                mAppearSkillId = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

inline void EnemySeaLizerd::ControlAppear() {
    mGuard = 0;
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        FinishAction();
        mInertia = 0.0f;
        mVelocity.Set(0.0f, 0.0f, 0.0f);
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
        StartOneMotion(MOTION_ID::CH_SK01B, 0, 0, -1.0f, -1.0f);
        const db::Skill* skill = db::GetSkill(mAppearSkillId);
        atn::Vector3 position = mPosition;
        position.y += 5.0f;
        BattleTask* battle = BattleTask::instance_;
        battle->Explode(this, skill, battle->GetHitId(), position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
    }
}

void EnemySeaLizerd::Execute() {
    if (mRemote) {
        ExecuteChara();
        return;
    }
    switch (mActionMode) {
    case ACTION_MODE_JUMP_OUT:
        ControlAppear();
        Update();
        UpdateStatus();
        break;
    case ACTION_MODE_THROW:
        UpdateThrow();
        Update();
        UpdateStatus();
        break;
    default:
        if (IsLiving() && mCtrlMode == CONTROL_MODE_AI && mAIData.mBattleMode == 1 && mAIData.mTarget != 0) {
            if (mActionWaitTimer > 0) {
                mActionWaitTimer--;
            } else {
                mThrowTimer++;
                if (mThrowTimer >= mThrowWaitTime) {
                    StartThrow();
                } else if (mDamageCount >= mSwimDamageCount && mInWater) {
                    StartJumpOut();
                }
            }
        }
        if (mActionMode < ACTION_MODE_JUMP_OUT) {
            if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_FALL_DEAD) {
                mDamageCount = mSwimDamageCount;
                mActionWaitTimer = 60;
            }
            ExecuteChara();
        } else {
            Update();
        }
        break;
    }
}

void EnemySeaLizerd::StartThrow() {
    const atn::Matrix3x4* head = mModel.GetNodeMatrix("head");
    atn::Vector3 start = head->GetTranslation();
    atn::Vector3 end = mAIData.mTarget->GetPosition();
    end.y += 11.0f;
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_SHOT | atn::ColliList::QUERY_NO_CHARA |
                                                  2, 0, 0)) {
        mThrowTimer -= 30;
    } else {
        mActionMode = ACTION_MODE_THROW;
        mThrown = 0;
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 1, 0.2f, 1);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mThrowTarget = mAIData.mTarget;
        mThrowTimer = 0;
    }
}

void EnemySeaLizerd::UpdateThrow() {
    mGuard = 0;
    if (mThrown == 0) {
        atn::Vector3 direction = mThrowTarget->GetPosition() - mPosition;
        direction.y = 0.0f;
        atn::DirectionToRotation(direction);
        float angle = atn::NormalizeAngle(direction.y - mRotation.y);
        angle *= 0.3f;
        mRotation.y = atn::NormalizeAngle(mRotation.y + angle);
        if (mModel.GetMotionFrame(0) >= 21.0f) {
            mThrown = 1;
            const db::Skill* skill = db::GetSkill(mThrowSkillId);
            const atn::Matrix3x4* head = mModel.GetNodeMatrix("head");
            atn::Vector3 position = head->GetTranslation();
            direction = mThrowTarget->GetPosition() - position;
            direction.y += 8.0f;
            // Speed upwards that makes the object fall onto the target.
            float squareLength = direction.x * direction.x + direction.z * direction.z;
            float distance = sqrt(squareLength);
            float time = distance / skill->mEffect.mBulletSpeed;
            float gravity = -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
            float speed = direction.y / time + -0.5f * time * gravity;
            direction.y = 0.0f;
            direction.Normalize();
            direction *= skill->mEffect.mBulletSpeed;
            direction.y = speed;
            float power = skill->mEffect.mBulletSpeed;
            float scale = 1.0f / power;
            direction *= scale;
            BattleTask::instance_->Throw(this, skill, position, direction, 0, 0, 0, 0.0f, 1.0f);
        }
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        FinishAction();
    }
}

void EnemySeaLizerd::StartJumpOut() {
    mActionMode = ACTION_MODE_JUMP_OUT;
    mThrown = 0;
    mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 1, 0.2f, 1);
    mModel.SetActiveSetNum(1);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionFrame(0, 6.0f);
    mDamageCount = 0;
    mJumpStart = mPosition;
    mJumpEnd = mAIData.mTarget->GetPosition() + mAIData.mTarget->GetDirection();
    atn::Vector3 start = mJumpEnd;
    start.y += 5.0f;
    atn::Vector3 end = mJumpEnd;
    end.y -= 20.0f;
    atn::ColliResult entry;
    atn::ColliList* list = atn::ColliList::instance_;
    if (list->FindSegmentHit(&entry, start, end, GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mJumpEnd = entry.mContact;
    }
    atn::Vector3 direction = mJumpEnd - mPosition;
    direction.y = 0.0f;
    atn::DirectionToRotation(direction);
    mRotation = direction;
    start = mPosition;
    end = mPosition;
    start.y += 30.0f;
    BattleTask::instance_->PlaySplash(start, end, 5.0f);
}

void EnemySeaLizerd::UpdateMotionCallback() {
    if (mActionMode == ACTION_MODE_JUMP_OUT) {
        float rate = mModel.GetMotionFrame(0) / mModel.GetMotionEndFrame(0);
        atn::Vector3& translation = mModel.GetMotionBuffers()[mReferenceNodeNo].mTranslation;
        mPosition = translation + atn::Lerp(mJumpStart, mJumpEnd, rate);
        translation.Set(0.0f, 0.0f, 0.0f);
    }
}

void EnemySeaLizerd::Damaged(AttackInfo& info, int unused) {
    if (mActionMode != ACTION_MODE_JUMP_OUT) {
        ApplyDamage(info);
        DamagedSub(info);
    }
}

void EnemySeaLizerd::DamagedSub(AttackInfo& info) {
    EnemyTask::DamagedSub(info);
    if (GetRemote()) {
        return;
    }
    if (mInWater) {
        mDamageCount++;
    }
    if (mActionMode >= ACTION_MODE_JUMP_OUT && mCtrlMode != CONTROL_MODE_AI) {
        mActionMode = ACTION_MODE_NORMAL;
    }
}

bool EnemySeaLizerd::IsEnableKyoro() const {
    if (mActionMode >= ACTION_MODE_JUMP_OUT) {
        return false;
    }
    return EnemyTask::IsEnableKyoro();
}

bool EnemySeaLizerd::IsAboutToAttack() {
    if (mActionMode == ACTION_MODE_THROW && mModel.GetMotionFrame(0) > 5.0f && mModel.GetMotionFrame(0) < 21.0f) {
        return true;
    }
    return EnemyTask::IsAboutToAttack();
}

