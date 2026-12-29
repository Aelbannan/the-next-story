#include "chr/ControlWall.h"
#include "chr/ControlCharge.h"

#include <boost/bind.hpp>
#include <math.h>
#include <stdlib.h>

#include "Arms.h"
#include "BattleTask.h"
#include "Config.h"
#include "GameCamera.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "db/Skill.h"

namespace chr {

ControlWallUp::ControlWallUp(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& direction)
    : ControlMoveCursor(owner), mMoveTimer(15.0f), mTimer(300.0f), mSlashNext(false), mUnk4D(false), mCanceled(false),
      mSlashTarget(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_WALL_UP);
    atn::Model* model = mOwner->GetModel();
    mDirection = direction;
    mDirection.y = 0.0f;
    if (mDirection.GetSquareLength() < 0.00001f) {
        mDirection = mOwner->GetDirection();
    } else {
        mDirection.Normalize();
    }
    mWallPosition = position - mDirection * 5.0f;
    mCursorPosition = mOwner->GetPosition() - mDirection * 30.0f;
    if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW) && mCursorPosition.y > 55.0f) {
        mCursorPosition.y = 55.0f;
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IMS06A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.3f);
    mOwner->SetSkill(db::GetSkill(db::SKILL_ID_VERTICAL_SLICE));
    mOwner->mProgramAction.mTarget = mCursorPosition;
    mOwner->mProgramAction.mRadius = mOwner->GetSkill()->mEffect.mRadius;
    mStartHeight = mBasePosition.y;
}

int ControlWallUp::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    mOwner->SetPosition(atn::Lerp(mWallPosition, mBasePosition, mMoveTimer / 15.0f));
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    mOwner->SetSkill(db::GetSkill(db::SKILL_ID_VERTICAL_SLICE));
    if (mMoveTimer > 0.0f) {
        mMoveTimer -= atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
    } else {
        mTimer -= atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 7.0f) {
        model->SetMotionSpeed(0, 0.1f);
    }
    if (mTimer <= 0.0f) {
        result = 1;
    }
    if (mOwner->IsPlayer()) {
        float length = 90.0f;
        float angle = -(float)M_PI * 0.8f;
        if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_FAR)) {
            length *= 3.0f;
            angle = -(float)M_PI * 0.9f;
        }
        if (mMoveTimer <= 0.0f) {
            if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW) && mBasePosition.y > 55.0f) {
                mBasePosition.y = 55.0f;
            }
            MoveCursor(0, 5.0f, length, angle);
        }
        mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 5.0f) {
            if (Config::Order()->GetKeyInput().On(CharaPadData::ACTION_DECIDE)) {
                mSlashNext = true;
                result = 1;
            }
            if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANCEL)) {
                result = 1;
            }
        }
        mOwner->mProgramAction.mTarget = mCursorPosition;
        mOwner->mProgramAction.mRadius = mOwner->GetSkill()->mEffect.mRadius;
        atn::Vector3 start(mOwner->GetPosition());
        start.y = 10.0f + mBasePosition.y;
        atn::Vector3 end(mCursorPosition);
        end.y += 10.0f;
        atn::ColliResult entry;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          atn::ColliAttribute::FLAG_PASS_PLAYER |
                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
            BattleTask::Order()->mAimEffColor = atn::Color(0.6f, 0.6f, 0.6f, 1.0f);
        } else {
            BattleTask::Order()->mAimEffColor = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
        }
    } else {
        const CharaAIData* data = mOwner->GetAIData();
        mCursorPosition = data->GetTargetPosition(mOwner->GetMainArms()->GetCategory());
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 4.0f) {
            mSlashNext = true;
            result = 1;
        }
        if (mUnk4D) {
            if (Config::Order()->GetKeyInput().On(CharaPadData::ACTION_CHARGE)) {
                mUnk4D = false;
            }
        }
    }
    if (result != 0 && mSlashNext && mSlashTarget == 0) {
        if (MP::Manager2::instance_ == 0 && GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LAST &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 8) {
            mBasePosition.y = mCursorPosition.y = mStartHeight;
        }
        atn::Vector3 start(mBasePosition);
        start.y = mBasePosition.y;
        AdjustGoalPosition(mOwner, start, mCursorPosition);
        if (MP::Manager2::instance_ == 0 && GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LAST &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 8) {
            atn::ColliResult entry;
            atn::Vector3 top(mCursorPosition);
            atn::Vector3 bottom(mCursorPosition);
            top.y += 3.0f;
            bottom.y -= 100.0f;
            unsigned int mask = mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, top, bottom, mask, 0, 0) != 0) {
                mCursorPosition.y = entry.mContact.y;
            }
        }
    }
    if (mCanceled) {
        mSlashNext = false;
        result = 1;
    }
    if (result != 0 && !mSlashNext && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW)) {
        mBasePosition.y = mCursorPosition.y = mStartHeight;
    }
    return result;
}

boost::function<void()> ControlWallUp::GetNextFunc() const {
    if (mSlashNext) {
        if (mSlashTarget != 0) {
            return mSlashTarget->GetSpecialWallSlashFunc(mOwner);
        }
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlWallSlash(mOwner, mCursorPosition, 0));
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlWallDown(mOwner, mBasePosition));
}

void ControlWallUp::UpdateMotionCallback() {
    float rate = 1.0f - mMoveTimer / 15.0f;
    atn::Vector3 offset(0.0f, 0.0f, 5.0f * rate);
    mOwner->GetModel()->mMotionBuffers[mOwner->GetReferenceNodeNo()].mTranslation += offset;
}

void ControlWallUp::Cancel() {
    mOwner->SetPosition(mBasePosition);
}

int ControlWallDown::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    float rate = MIN(1.0f, model->GetMotionFrame(0) / model->GetMotionEndFrame(0));
    mOwner->SetPosition(atn::Lerp(mStartPosition, mGoalPosition, rate));
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_AI) {
            mOwner->ClearAiAction(0, 1, 1, 1);
        }
        result = 1;
    }
    return result;
}

void ControlWallDown::Cancel() {
    mOwner->SetPosition(mGoalPosition);
}

ControlWallSlash::ControlWallSlash(CharaTask* owner, const atn::Vector3& target, const atn::Vector3* returnPosition)
    : ControlBase(owner), mTimer(26.0f), mHitDone(0), mHasReturnPosition(returnPosition != 0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_WALL_SLASH);
    atn::Model* model = mOwner->GetModel();
    mStartPosition = mOwner->GetPosition();
    mTargetPosition = target;
    if (returnPosition != 0) {
        mReturnPosition = *returnPosition;
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IMS06B, 1.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    atn::Vector3 direction(mTargetPosition.x - mStartPosition.x, 0.0f, mTargetPosition.z - mStartPosition.z);
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    mPosition = mStartPosition;
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STRONG_SKILL_1, 0, 1.0f, 10.0f);
    }
}

// Hits everything around the position with a skill.
inline void ControlWallSlash::Hit(const db::Skill* skill, const atn::Vector3& position, const atn::Vector3& rotation) {
    BattleTask* task = BattleTask::Order();
    task->Explode(mOwner, skill, task->GetHitId(), position, rotation, 0.0f, 0, 30, -1, -1, 1.0f);
}

int ControlWallSlash::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mOwner->IsPlayer()) {
        mTimer -= atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
        float rate = MAX(0.0f, mTimer / 26.0f);
        atn::Vector3 position(atn::Lerp(mTargetPosition, mStartPosition, rate));
        mPosition = position;
        float height = MAX(0.0f, MIN(1.0f, (5.0f * 0.16f - 5.0f * (rate - 0.4f) * (rate - 0.4f)) / 0.64f));
        position.y += 30.0f * height;
        mPosition.y += 15.0f * height;
        mOwner->SetPosition(position);
        if (mHitDone == 0 && mTimer <= 0.0f) {
            mHitDone = 1;
            mOwner->ClearChant();
            Hit(mOwner->GetSkill(), mOwner->GetPosition(), mOwner->GetRotation());
            if (mOwner->GetStatus()->HasTensionTime()) {
                const db::Skill* bonusSkill = db::GetSkill(db::SKILL_ID_DIFFUSE_ACCELERATE);
                BattleTask* bonusTask = BattleTask::Order();
                bonusTask->ApplySkillInRange(mOwner, bonusSkill, bonusTask->GetHitId(), mOwner->GetPosition(), 0, 30,
                                             -1, 1);
                if (mOwner->HasBufferedSkill(db::SKILL_ID_DIFFUSE_ACCELERATE, 0)) {
                    mOwner->RemoveBufferedSkill(bonusSkill, mOwner);
                }
            }
            if (mOwner->mMainArms != 0 && mOwner->mMainArms->mIsUseLimited != 0) {
                mOwner->mMainArms->mUseNum = MAX(mOwner->mMainArms->mUseNum - 1, 0);
            }
        }
        if (MP::Manager2::instance_ == 0) {
            if (mTimer > 7.0f) {
                atn::RenderConfig::instance_->SetFrameStep(0.5f);
            } else {
                atn::RenderConfig::instance_->SetFrameStep(1.0f);
            }
        }
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            return 1;
        }
    }
    return 0;
}

atn::Vector3 ControlWallSlash::GetDirection() const {
    return mTargetPosition;
}

int ControlWallSlash::IsAttackingFrame() const {
    return mTimer < 10.0f;
}

atn::Vector3 ControlWallSlash::GetPosition() const {
    return mPosition;
}

void ControlWallSlash::Cancel() {
    atn::RenderConfig::instance_->SetFrameStep(1.0f);
    if (mHasReturnPosition != 0) {
        mOwner->SetPosition(mReturnPosition);
    } else {
        mOwner->SetPosition(mTargetPosition);
    }
}

boost::function<void()> ControlWallSlash::GetNextFunc() const {
    if (mHasReturnPosition != 0) {
        return boost::bind(&CharaTask::StartBackStep, mOwner, mReturnPosition, false);
    }
    return ControlBase::GetNextFunc();
}

int ControlWallSlash::IsHitDone() {
    return mHitDone;
}

}  // namespace chr
