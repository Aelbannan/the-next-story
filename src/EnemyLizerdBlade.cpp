#include "EnemyLizerdBlade.h"

#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Event/CommonData.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "gs/NpcSetPoint.h"

inline void EnemyLizerdBlade::FinishAction() {
    mActionMode = ACTION_MODE_NORMAL;
    ClearAiAction(0, 1, 1, 1);
    ResetControl(0, 0, 0);
}

EnemyLizerdBlade::EnemyLizerdBlade(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, point->mCharaId), mActionState(0), mPressTimer(0), mPressWaitTime(120),
      mPressSkillId(db::SKILL_ID_VERTICAL_SLICE), mTackleTimer(0), mTackleWaitTime(120), mTackleSkillId(0), mTarget(0) {
    mDissolveHeight = 45.0f;
    Event::String path("/database/chara/special/db_em_lizerd_blade.csv");
    const char* name = strstr(point->mUserData, "db_name=");
    if (name != 0) {
        path = name + 8;
        path = "/database/chara/special/" + path;
    }
    mParamFile.LoadRequest(path.c_str());
    mModel.LoadMotion(MOTION_ID::CH_SK01A, "na000_skd02_00.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK02A, "na000_skd02a_01.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK02B, "na000_skd02b_01.motion");
    mModel.LoadMotion(MOTION_ID::CH_SK02C, "na000_skd02c_01.motion");
    mNoDetect = 1;
}

bool EnemyLizerdBlade::Query() {
    if (mParamFile.IsLoading()) {
        return false;
    }
    if (EnemyTask::Query()) {
        ReadParameter();
        mUseAttackedSpecial = 1;
        mCharaFlags |= CHARA_FLAG_DUCK_PASS_WALLS;
        return true;
    }
    return false;
}

void EnemyLizerdBlade::ReadParameter() {
    unsigned int size = mParamFile.GetSize();
    atn::Csv csv(mParamFile.GetBuffer(), size);
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            if (strcmp(cell, "PressWaitTime") == 0) {
                mPressWaitTime = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "PressSkillId") == 0) {
                mPressSkillId = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "TackleWaitTime") == 0) {
                mTackleWaitTime = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "TackleSkillId") == 0) {
                mTackleSkillId = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void EnemyLizerdBlade::Execute() {
    switch (mActionMode) {
    case ACTION_MODE_PRESS:
        UpdatePress();
        Update();
        UpdateStatus();
        break;
    case ACTION_MODE_TACKLE:
        UpdateTackle();
        Update();
        UpdateStatus();
        break;
    default:
        if (IsLiving() && mCtrlMode == CONTROL_MODE_AI) {
            bool active = false;
            if (mAIData.mBattleMode != 0 && mAIData.mPick.IsNotSearching() && mAIData.mTarget != 0 &&
                mAIData.mTarget->mAIData.mBattleMode != 0) {
                active = true;
            }
            if (active) {
                mPressTimer++;
                mTackleTimer++;
                if (mPressSkillId > 0 && mPressTimer >= mPressWaitTime) {
                    StartPress();
                } else if (mTackleSkillId > 0 && mTackleTimer >= mTackleWaitTime) {
                    StartTackle();
                }
            }
        }
        if (mActionMode < ACTION_MODE_PRESS) {
            ExecuteChara();
        } else {
            Update();
            UpdateStatus();
        }
        break;
    }
}

void EnemyLizerdBlade::StartTackle() {
    atn::Vector3 start = mPosition;
    atn::Vector3 end = mAIData.mTarget->GetPosition();
    start.y += 8.0f;
    end.y += 8.0f;
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                  0, 0)) {
        mTackleTimer -= 30;
    } else {
        mActionMode = ACTION_MODE_TACKLE;
        mActionState = 0;
        mModel.SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mTarget = mAIData.mTarget;
        mTackleTimer = 0;
    }
}

void EnemyLizerdBlade::UpdateTackle() {
    if (mCtrlMode != CONTROL_MODE_AI) {
        mActionMode = ACTION_MODE_NORMAL;
        return;
    }
    mGuard = 0;
    if (mActionState == 0) {
        atn::Vector3 direction = mTarget->GetPosition() - mPosition;
        direction.y = 0.0f;
        atn::DirectionToRotation(direction);
        float angle = atn::NormalizeAngle(direction.y - mRotation.y);
        angle *= 0.3f;
        mRotation.y = atn::NormalizeAngle(mRotation.y + angle);
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            mModel.SetMotion(0, MOTION_ID::CH_SK02B, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.5f);
            mTackleFrame = 0.0f;
            mActionState++;
            mHitId = BattleTask::instance_->GetHitId();
            mAIData.mStuckCount = 0;
        }
    } else if (mActionState == 1) {
        mTackleFrame += atn::RenderConfig::instance_->GetFrameStep();
        atn::Vector3 moved = mPosition;
        MoveWithTurn(1.0f, mRotation, 1.8f, 1);
        atn::Vector3 position = mPosition + GetDirection() * 14.0f;
        BattleTask* battle = BattleTask::instance_;
        battle->Explode(this, db::GetSkill(mTackleSkillId), mHitId, position, mRotation, 0.0f, 0, 30, -1, -1, 1.0f);
        moved -= mPosition;
        moved.y = 0.0f;
        if (mInertia > 1.0f && moved.GetSquareLength() < 0.2f) {
            mAIData.mStuckCount++;
        } else {
            mAIData.mStuckCount = 0;
        }
        if (mTackleFrame > 60.0f || mAIData.mStuckCount > 2) {
            mAIData.mStuckCount = 0;
            mModel.SetMotion(0, MOTION_ID::CH_SK02C, 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
            mActionState++;
        }
    } else {
        MoveWithTurn(0.0f, mRotation, 1.0f, 1);
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            FinishAction();
        }
    }
}

void EnemyLizerdBlade::StartPress() {
    atn::Vector3 start = mPosition;
    atn::Vector3 end = mAIData.mTarget->GetPosition();
    start.y += 10.0f;
    end.y += 10.0f;
    if ((start - end).GetSquareLength() > 900.0f) {
        mPressTimer -= 30;
        return;
    }
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                  0, 0)) {
        mPressTimer -= 30;
    } else {
        mActionMode = ACTION_MODE_PRESS;
        mActionState = 0;
        mModel.SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 0, 0, 0.1f, 1);
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mTarget = mAIData.mTarget;
        mPressTimer = 0;
    }
}

void EnemyLizerdBlade::UpdatePress() {
    if (mCtrlMode != CONTROL_MODE_AI) {
        mActionMode = ACTION_MODE_NORMAL;
        return;
    }
    mGuard = 0;
    if (mActionState == 0) {
        if (mModel.GetMotionFrame(0) < 25.0f) {
            atn::Vector3 direction = mTarget->GetPosition() - mPosition;
            direction.y = 0.0f;
            if (direction.GetSquareLength() > 0.0001f) {
                direction.Normalize();
            }
            float y = atn::GetRotationFromDirection(direction).y;
            float angle = atn::NormalizeAngle(y - mRotation.y);
            angle *= 0.3f;
            mRotation.y = atn::NormalizeAngle(mRotation.y + angle);
            mJumpStart = GetPosition();
            mJumpEnd = mTarget->GetPosition() - direction * 3.0f;
            atn::Vector3 start = mJumpEnd;
            atn::Vector3 end = mJumpEnd;
            start.y += 5.0f;
            end.y -= 5.0f;
            unsigned int mask = GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, 0)) {
                mJumpEnd.y = entry.mContact.y;
            }
        } else {
            float rate = (mModel.GetMotionFrame(0) - 25.0f) / 25.0f;
            rate = 1.0f < rate ? 1.0f : rate;
            mPosition = atn::Lerp(mJumpStart, mJumpEnd, rate);
            if (mModel.GetMotionFrame(0) >= 51.0f) {
                mActionState++;
                BattleTask* battle = BattleTask::instance_;
                int hitId = battle->GetHitId();
                battle->Explode(this, db::GetSkill(mPressSkillId), hitId, mPosition, mRotation, 0.0f, 0, 30, -1, -1,
                                1.0f);
            }
        }
    }
    if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
        FinishAction();
    }
}

void EnemyLizerdBlade::ControlMotion() {
    if (mActionMode == ACTION_MODE_TACKLE) {
        return;
    }
    EnemyTask::ControlMotion();
}

void EnemyLizerdBlade::Damaged(AttackInfo& info, int unused) {
    info.mForce *= 0.0f;
    ApplyDamage(info);
    DamagedSub(info);
}

void EnemyLizerdBlade::DamagedSub(AttackInfo& info) {
    EnemyTask::DamagedSub(info);
    if (mActionMode >= ACTION_MODE_PRESS && mCtrlMode != CONTROL_MODE_AI) {
        mActionMode = ACTION_MODE_NORMAL;
    }
}

bool EnemyLizerdBlade::IsEnableKyoro() const {
    if (mActionMode >= ACTION_MODE_PRESS) {
        return false;
    }
    return EnemyTask::IsEnableKyoro();
}

