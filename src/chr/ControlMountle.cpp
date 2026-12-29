#include "chr/ControlMountle.h"

#include <math.h>
#include <stdlib.h>

#include <boost/bind.hpp>

#include "BattleTask.h"
#include "CharaTask.h"
#include "Config.h"
#include "GameVoice.h"
#include "MemoryTag.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"

namespace chr {

ControlMountle::ControlMountle(CharaTask* owner, const atn::Vector3& direction, float moveSpeed)
    : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_MOUNTLE);
    atn::Model* model = mOwner->GetModel();
    mDirection = direction;
    mSpeed = moveSpeed;
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    mStartPosition = mOwner->GetPosition();
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IOA00, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_CLIMB_OVER_LAND, 0, 1.0f, 10.0f);
    }
    mRiseEndFrame = 9.0f;
    mMoveStartFrame = 5.0f;
    mMoveEndFrame = 38.0f;
}

int ControlMountle::Execute() {
    float move = 0.0f;
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if (model->GetMotionFrame(0) > mMoveStartFrame && model->GetMotionFrame(0) <= mMoveEndFrame) {
        move = 1.0f;
    }
    if (model->GetMotionFrame(0) <= mRiseEndFrame) {
        atn::ColliResult entry;
        float radius = mOwner->mColliSphere.mRadius;
        atn::Vector3 start(mOwner->GetPosition());
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * 1.0f * atn::RenderConfig::instance_->GetFrameStep();
        position.y += 9.0f / mRiseEndFrame * atn::RenderConfig::instance_->GetFrameStep();
        mOwner->SetPosition(position);
        atn::Vector3 end(mOwner->GetPosition());
        end.y += 10.0f;
        start.y = end.y;
        end += mDirection * radius;
        unsigned int mask = mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, mask, 0, 0) != 0) {
            position = entry.mContact - mDirection * radius;
            position.y = mOwner->GetPosition().y;
            mOwner->SetPosition(position);
        }
        return 0;
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 5.0f) {
        if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_AI) {
            mOwner->ClearAiAction(0, 1, 1, 1);
        }
        result = 1;
    }
    UpdateAttack();
    mOwner->MoveWithTurn(move, atn::GetRotationFromDirection(mDirection), mSpeed, 0);
    return result;
}

void ControlMountle::UpdateAttack() {}

atn::Vector3 ControlMountle::GetPosition() const {
    atn::Vector3 position(mOwner->GetPosition());
    float frame = mOwner->GetModel()->GetMotionFrame(0);
    if (frame <= 20.0f) {
        position.y = mStartPosition.y;
    } else if (frame <= 30.0f) {
        position.y = atn::Lerp(mOwner->GetPosition().y, mStartPosition.y, (30.0f - frame) / 10.0f);
    }
    return position;
}

ControlMountleQuadruped::ControlMountleQuadruped(CharaTask* owner, const atn::Vector3& direction, float moveSpeed)
    : ControlMountle(owner, direction, moveSpeed) {
    mRiseEndFrame = 5.0f;
    mMoveStartFrame = -1.0f;
    mMoveEndFrame = 26.0f;
}

void ControlMountleQuadruped::UpdateAttack() {
    float frame = mOwner->GetModel()->GetMotionFrame(0);
    if (frame > 22.0f && frame <= 26.0f) {
        int hitId = BattleTask::instance_->GetHitId();
        BattleTask::instance_->Attack(0, 0, mOwner, mOwner->GetSkill(), hitId, 0.0f, 30, -1);
    }
}

ControlGuardMountle::ControlGuardMountle(CharaTask* owner, const atn::Vector3& direction) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP);
    atn::Model* model = mOwner->GetModel();
    mOwner->SetGuard(0);
    mOwner->SetGuardStance(0);
    mOwner->StopMove();
    mDirection = direction;
    float dot = mOwner->GetDirection().Dot(direction);
    if (dot > atn::math::Cos((float)M_PI / 4.0f)) {
        model->SetMotion(0, MOTION_ID::CH_GMA06, 0.0f, 0, 0, 0.1f, 1);
        mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    } else if (dot > atn::math::Cos((float)M_PI * 3.0f / 4.0f)) {
        float angle = atn::GetRotationFromDirection(direction).y;
        if (atn::NormalizeAngle(angle - mOwner->GetRotation().y) > 0.0f) {
            model->SetMotion(0, MOTION_ID::CH_GMA04, 0.0f, 0, 0, 0.1f, 1);
            mOwner->SetRotation(atn::GetRotationFromDirection(mDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f))));
        } else {
            model->SetMotion(0, MOTION_ID::CH_GMA07, 0.0f, 0, 0, 0.1f, 1);
            mOwner->SetRotation(atn::GetRotationFromDirection(mDirection.Cross(atn::Vector3(0.0f, -1.0f, 0.0f))));
        }
    } else {
        model->SetMotion(0, MOTION_ID::CH_GMA05, 0.0f, 0, 0, 0.1f, 1);
        mOwner->SetRotation(atn::GetRotationFromDirection(-mDirection));
    }
    mSpeed = 40.0f / model->GetMotionEndFrame(0);
    mStartPosition = mOwner->GetPosition();
    mFallSpeed = 0.0f;
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGuardMountle::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (model->IsMotionLoop(0)) {
        return 1;
    }
    if (model->GetMotionFrame(0) < model->GetMotionEndFrame(0)) {
        atn::ColliResult entry;
        if (model->GetMotionFrame(0) < 19.0f) {
            float radius = mOwner->mColliSphere.mRadius;
            atn::Vector3 start(mOwner->GetPosition());
            atn::Vector3 position(mOwner->GetPosition());
            position += mDirection * mSpeed * atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
            position.y += 9.0f / 19.0f * atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
            mOwner->SetPosition(position);
            atn::Vector3 end(mOwner->GetPosition());
            end.y += 10.0f;
            start.y = end.y;
            end += mDirection * radius;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                              mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                              0, 0) != 0) {
                position = entry.mContact - mDirection * radius;
                position.y = mOwner->GetPosition().y;
                mOwner->SetPosition(position);
            }
            return 0;
        }
        atn::Vector3 move(
            mDirection * mSpeed * atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0));
        mFallSpeed += Config::instance_->GetGravity() * atn::RenderConfig::instance_->GetFrameStep();
        move.y = mFallSpeed - 1.0f;
        atn::Vector3 before(mOwner->GetPosition());
        atn::Sphere sphere = mOwner->GetColliSphere(mOwner->GetPosition());
        unsigned int mask = mOwner->GetColliMask();
        int isHit = atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius, mask,
                                               mOwner->GetColliCapsule(), 0);
        atn::Vector3 position;
        position = entry.mPosition;
        position -= mOwner->GetColliOffset();
        position.y -= sphere.mRadius;
        mOwner->SetPosition(position);
        if (isHit != 0 && before.y - position.y < 0.95f * -move.y) {
            move.y = 0.0f;
            mFallSpeed = 0.0f;
        }
        mOwner->SetVelocity(move);
        return 0;
    }
    if (mOwner->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_AI) {
        mOwner->ClearAiAction(0, 1, 1, 1);
    }
    mOwner->MoveWithTurn(1.0f, mOwner->GetRotation(), mSpeed, 0);
    return 1;
}

atn::Vector3 ControlGuardMountle::GetPosition() const {
    atn::Vector3 position(mOwner->GetPosition());
    float frame = mOwner->GetModel()->GetMotionFrame(0);
    if (frame < 19.0f) {
        position.y = mStartPosition.y;
    } else if (frame < 29.0f) {
        position.y = atn::Lerp(mStartPosition.y, mOwner->GetPosition().y, (frame - 19.0f) / 10.0f);
    }
    return position;
}

ControlWallMountle::ControlWallMountle(CharaTask* owner, const atn::Vector3& direction, const atn::Vector3& position,
                                       int fromJump)
    : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP);
    atn::Model* model = mOwner->GetModel();
    mOwner->SetGuard(0);
    mOwner->SetGuardStance(0);
    mOwner->StopMove();
    model->SetMotion(0, MOTION_ID::CH_IMS16_00, 0.0f, 0, 0, 0.1f, 1);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.2f);
    if (fromJump != 0) {
        model->SetMotionFrame(0, 10.0f);
    }
    mTime = 0.0f;
    mWallPosition = position;
    mStartPosition = mOwner->GetPosition();
    mWallPosition.y = mStartPosition.y;
    atn::ColliResult entry;
    atn::Vector3 start(mStartPosition);
    atn::Vector3 end(position + direction);
    start.y = end.y;
    atn::Vector3 normal(-direction);
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0) != 0) {
        normal = entry.mNormal;
    }
    normal.y = 0.0f;
    if (normal.GetSquareLength() > 0.001f) {
        normal.Normalize();
    } else {
        normal = -mOwner->GetDirection();
    }
    mDirection = -normal;
    mWallPosition -= mDirection * 3.0f;
    if (fromJump == 0) {
        mWallPosition.y += 5.0f;
    }
    mGoalPosition = mWallPosition + mDirection * 10.0f;
    start = mGoalPosition;
    end = mGoalPosition;
    start.y += 35.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0) != 0) {
        mGoalPosition = entry.mContact;
    } else {
        mGoalPosition = mWallPosition;
        mGoalPosition.y += 20.0f;
    }
    if (fromJump != 0) {
        mWallPosition.y = mGoalPosition.y - 25.0f;
    }
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
}

int ControlWallMountle::Execute() {
    atn::Model* model = mOwner->GetModel();
    mTime += atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
    float rate = MIN(1.0f, model->GetMotionFrame(0) / 40.0f);
    atn::Vector3 position(mOwner->GetPosition());
    if (mTime < 8.0f) {
        position = atn::Lerp(mStartPosition, mWallPosition, mTime / 8.0f);
        position.y = atn::Lerp(position.y, mGoalPosition.y, mTime / 8.0f * rate);
    } else {
        position.y = atn::Lerp(mWallPosition.y, mGoalPosition.y, rate);
        position.x = atn::Lerp(mWallPosition.x, mGoalPosition.x,
                               MIN(1.0f, MAX(0.0f, (model->GetMotionFrame(0) - 30.0f) / 10.0f)));
        position.z = atn::Lerp(mWallPosition.z, mGoalPosition.z,
                               MIN(1.0f, MAX(0.0f, (model->GetMotionFrame(0) - 30.0f) / 10.0f)));
    }
    mOwner->SetPosition(position);
    return model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 3.0f;
}

atn::Vector3 ControlWallMountle::GetPosition() const { return mOwner->GetPosition(); }

ControlJump::ControlJump(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& direction)
    : ControlBase(owner), mTime(0.0f) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP);
    atn::Model* model = mOwner->GetModel();
    mOwner->SetGuard(0);
    mOwner->SetGuardStance(0);
    mOwner->StopMove();
    model->SetMotion(0, MOTION_ID::CH_IMS16_01, 0.0f, 0, 1, 0.1f, 1);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotionFrame(0, 0.0f);
    mDirection = direction;
    mStartPosition = position;
    atn::Vector3 move(0.0f, 0.0f, 0.0f);
    mSpeed = 1.3f;
    bool isWall = FindWall(move, direction);
    if (!isWall) {
        isWall = FindWall(move, direction * atn::RotMatrixY((float)M_PI / 180.0f * 5.0f));
    }
    if (!isWall) {
        isWall = FindWall(move, direction * atn::RotMatrixY(-(float)M_PI / 180.0f * 5.0f));
    }
    mHasWall = isWall;
    if (!mHasWall) {
        mOwner->SetInertia(mSpeed);
        mOwner->SetPushVelocity(move);
    } else {
        mOwner->mInertia = 1.0f;
    }
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
}

bool ControlJump::FindWall(atn::Vector3& move, const atn::Vector3& direction) {
    atn::Model* model = mOwner->GetModel();
    atn::ColliResult entry;
    float length = 65.0f;
    mClimbWall = false;
    bool result = false;
    atn::Vector3 start(mOwner->GetPosition());
    atn::Vector3 end;
    end = start + direction * length;
    start.y -= 3.0f;
    end.y -= 3.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0) != 0 &&
        ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
         Config::instance_->GetPlayerConfig().mWallMountleTest != 0)) {
        end = entry.mContact - entry.mNormal * 5.0f;
        float distance = (end - start).GetLength();
        move.y = atn::Lerp(1.0f, 2.0f, MIN(1.0f, MAX(0.0f, (distance - 20.0f) / 40.0f)));
        mSpeed = atn::Lerp(1.5f, 2.0f, MIN(1.0f, MAX(0.0f, (distance - 20.0f) / 40.0f)));
        mGoalPosition = end;
        mGoalPosition.y = mOwner->GetPosition().y;
        mDirection = end - start;
        mDirection.y = 0.0f;
        mDirection.Normalize();
        mMotionLength = atn::Lerp(10.0f, 15.0f, MIN(1.0f, MAX(0.0f, (distance - 30.0f) / 40.0f)));
        model->SetMotionSpeed(0, 15.0f / mMotionLength);
        mMotionLength = model->GetMotionEndFrame(0);
        result = true;
    }
    start = mOwner->GetPosition();
    end = start + direction * length;
    start.y += 3.0f;
    end.y += 3.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                      0) != 0 &&
        ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
         Config::instance_->GetPlayerConfig().mWallMountleTest != 0)) {
        float distance = (entry.mContact - start).GetLength();
        move.y = atn::Lerp(1.0f, 2.0f, MIN(1.0f, MAX(0.0f, (distance - 20.0f) / 40.0f)));
        mSpeed = atn::Lerp(1.5f, 2.0f, MIN(1.0f, MAX(0.0f, (distance - 20.0f) / 40.0f)));
        mGoalPosition = entry.mContact;
        mGoalPosition.y = mOwner->GetPosition().y + 10.0f;
        mDirection = end - start;
        mDirection.y = 0.0f;
        mDirection.Normalize();
        mMotionLength = atn::Lerp(10.0f, 15.0f, MIN(1.0f, MAX(0.0f, (distance - 30.0f) / 50.0f)));
        model->SetMotionSpeed(0, 15.0f / mMotionLength);
        mMotionLength = model->GetMotionEndFrame(0);
        result = true;
        mClimbWall = true;
    }
    return result;
}

int ControlJump::Execute() {
    atn::Model* model = mOwner->GetModel();
    mTime += atn::RenderConfig::instance_->GetFrameStep() * model->GetMotionSpeed(0);
    if (mHasWall) {
        float rate = 0.9f * MIN(1.0f, mTime / 25.0f) + 0.1f * MIN(1.0f, MAX(0.0f, (mTime - 25.0f) / 8.0f));
        mOwner->SetPosition(atn::Lerp(mStartPosition, mGoalPosition, rate));
        if (mClimbWall) {
            return rate >= 0.85f;
        }
        return model->GetMotionFrame(0) > model->GetMotionEndFrame(0) - 8.0f;
    }
    if (mTime > 21.0f) {
        mSpeed *= 0.7f;
    }
    mOwner->MoveWithTurn(1.0f, atn::GetRotationFromDirection(mDirection), mSpeed, 0);
    if (model->GetMotionFrame(0) > 25.0f) {
        model->SetMotionSpeed(0, 1.5f);
    } else if (model->GetMotionFrame(0) > 11.0f) {
        if (mOwner->mVelocity.y < -0.01f) {
            model->SetMotionSpeed(0, MAX(0.1f, model->GetMotionSpeed(0) - 0.1f));
        } else {
            model->SetMotionSpeed(0, 1.0f);
        }
    }
    return model->GetMotionFrame(0) > model->GetMotionEndFrame(0) - 8.0f;
}

atn::Vector3 ControlJump::GetPosition() const { return mOwner->GetPosition(); }

boost::function<void()> ControlJump::GetNextFunc() const {
    if (mClimbWall) {
        if (mOwner->GetPosition().y >= 90.0f) {
            return boost::bind(&CharaTask::StartWallUp, mOwner, mOwner->GetDirection());
        }
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlWallMountle(mOwner, mDirection, mGoalPosition, 1));
    }
    return ControlBase::GetNextFunc();
}

}  // namespace chr
