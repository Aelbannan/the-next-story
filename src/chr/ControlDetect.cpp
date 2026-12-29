#include "chr/ControlDetect.h"

#include <float.h>

#include "atn/MatrixUtil.h"

namespace chr {

ControlDetect::ControlDetect(CharaTask* owner, int time) : ControlBase(owner), mTimer(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_DETECT);
    if (mOwner->GetAIData()->mTarget != 0 && mOwner->GetAIData()->mTarget->GetModel()->GetNodeMatrix("neck") != 0) {
        mOwner->GetSightControl().SetTargetNode(mOwner->GetAIData()->mTarget->GetModel(), "neck",
                                                atn::constant::VEC3_ZERO, 0.3f);
    }
}

int ControlDetect::Execute() {
    float move = 0.0f;
    atn::Vector3 rotation(mOwner->GetRotation());
    float speed = 1.0f;
    if (--mTimer <= 0) {
        mOwner->GetSightControl().ClearTarget(0.3f);
        return 1;
    }
    mOwner->ControlActionSub(move, rotation, speed, 0);
    return 0;
}

ControlDetectHateAtt::ControlDetectHateAtt(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_DETECT);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMA16, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->mHide = 0;
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
}

int ControlDetectHateAtt::Execute() {
    float move = 0.0f;
    atn::Vector3 rotation;
    rotation = mOwner->GetRotation();
    float moveSpeed = 1.0f;
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetAIData()->mTarget != 0) {
        atn::Vector3 dir = mOwner->GetAIData()->mTarget->GetPosition() - mOwner->GetPosition();
        dir.y = 0.0f;
        if (!(atn::Abs(dir.GetSquareLength()) < FLT_EPSILON)) {
            dir.Normalize();
        }
        if (model->GetMotionEndFrame(0) > 0.0f) {
            float speed = model->GetMotionSpeed(0);
            mOwner->SetPosition(mOwner->GetPosition() - ((dir * 7.0f) / model->GetMotionEndFrame(0)) * speed);
        }
        atn::Vector3 curRot;
        curRot = mOwner->GetRotation();
        curRot.y = atn::GetRotationFromDirection(dir).y;
        mOwner->SetRotation(curRot);
        if (model->GetMotionFrame(0) >= 30.0f) {
            return 1;
        }
    }
    mOwner->ControlActionSub(move, rotation, moveSpeed, 0);
    return 0;
}

bool ControlDetect::EnableControlMotion() {
    return true;
}

}  // namespace chr
