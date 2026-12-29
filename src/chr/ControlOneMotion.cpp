#include "chr/ControlOneMotion.h"

#include <macros.h>

#include "atn/MatrixUtil.h"

namespace chr {

ControlOneMotion::ControlOneMotion(CharaTask* owner, int motionNo, int loop, int time, float startFrame, float endFrame)
    : ControlBase(owner), mLoop(loop), mLoopTime(0), mTime(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ONE_MOTION);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (startFrame >= 0.0f) {
        model->SetMotionFrame(0, startFrame);
    }
    model->ClearMotion(3, 0.0f);
    mEndFrame = endFrame >= 0.0f ? endFrame : model->GetMotionEndFrame(0);
    if (loop != 0 && time > 0) {
        mLoopTime = time;
    }
    mOwner->ClearTwist();
    mOwner->ClearUpperRandomMotion();
    mOwner->SetInertia(0.0f);
    mOwner->SetVelocity(atn::constant::VEC3_ZERO);
}

int ControlOneMotion::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mLoop == 0) {
        if (model->GetMotionFrame(0) >= mEndFrame) {
            return 1;
        }
    } else if (mLoopTime > 0) {
        if (mLoopTime <= ++mTime) {
            return 1;
        }
    }
    return 0;
}

ControlOneMotionTarget::ControlOneMotionTarget(CharaTask* owner, int motionNo, const atn::Matrix3x4* target, int loop)
    : ControlBase(owner), mTargetMatrix(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ONE_MOTION);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    model->ClearMotion(3, 0.0f);
    mOwner->ClearTwist();
    mOwner->ClearUpperRandomMotion();
    mOwner->SetInertia(0.0f);
    mOwner->SetVelocity(atn::constant::VEC3_ZERO);
}

int ControlOneMotionTarget::Execute() {
    atn::Model* model = mOwner->GetModel();
    atn::Vector3 pos(mOwner->GetPosition());
    atn::Vector3 targetPos = atn::GetTranslation(*mTargetMatrix);
    atn::Vector3 dir = targetPos - pos;
    dir.y = 0.0f;
    dir.Normalize();
    atn::Vector3 rot(mOwner->GetRotation());
    atn::Vector3 targetRot = atn::GetRotationFromDirection(dir);
    float angle = atn::NormalizeAngle(targetRot.y - rot.y);
    if (fabsf(angle) > (float)M_PI / 10.0f) {
        // BUG: meant to limit the turn to M_PI / 10, but the angle stays as it is.
        angle = (angle > 0.0f ? 1.0f : -1.0f) * fabsf(angle);
    }
    rot.y += angle;
    mOwner->SetRotation(rot);
    if (!model->IsMotionLoop(0) && model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

ControlOneMotionTransition::ControlOneMotionTransition(CharaTask* owner, int motionNo, const atn::Vector3& offset)
    : ControlBase(owner), mMove(offset) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ONE_MOTION);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    model->ClearMotion(3, 0.0f);
    mOwner->ClearTwist();
    mOwner->ClearUpperRandomMotion();
    mOwner->SetInertia(0.0f);
    mOwner->SetVelocity(atn::constant::VEC3_ZERO);
    mStartPosition = mOwner->GetPosition();
}

int ControlOneMotionTransition::Execute() {
    atn::Model* model = mOwner->GetModel();
    float rate = MIN(MAX(0.0f, model->GetMotionFrame(0) / model->GetMotionEndFrame(0)), 1.0f);
    mOwner->SetPosition(atn::Lerp(mStartPosition, mStartPosition + mMove, rate));
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

}  // namespace chr
