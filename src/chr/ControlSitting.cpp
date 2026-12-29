#include "chr/ControlSitting.h"

#include "atn/MatrixUtil.h"

namespace chr {

ControlSitting::ControlSitting(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& seat,
                               const atn::Vector3& rotation)
    : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_SITTING);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_PSN_MEET01A, 0.0f, 0, 0, 0.1f, 1);

    mStartPosition = position;
    mStartRotation = mOwner->GetRotation();
    mSeatPosition = seat;
    mSeatRotation = rotation;
    mSeatPosition.y = position.y;
    mTimer = 8;

    mOwner->SetPosition(position);
    mOwner->mVelocity = atn::Vector3(0.0f, 0.0f, 0.0f);
    mOwner->SetInertia(0.0f);
    mOwner->ClearTwist();
}

// Removed by the linker. Reconstructed from the order of the constants from 0x80882904 on, after the test in Execute;
// the name and body are not proven.
bool ControlSitting::IsStickFront() const {
    float limit = (float)M_PI / 2.0f;
    float angle = atn::NormalizeAngle(mOwner->GetStickRotation().y - mOwner->GetRotation().y);
    return fabsf(angle) < limit && mOwner->GetStickLength() > 0.4f;
}

int ControlSitting::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mTimer > 0) {
        mTimer--;
        float rate = (float)mTimer / 8.0f;
        mOwner->SetPosition(atn::Lerp(mSeatPosition, mStartPosition, rate));

        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y += atn::NormalizeAngle(mSeatRotation.y - mStartRotation.y) / 8.0f;
        mOwner->SetRotation(rotation);
    }

    if (model->GetMotionNo(0) == MOTION_ID::CH_PSN_MEET01A) {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            model->SetMotion(0, MOTION_ID::CH_PSN_MEET01B, 0.0f, 1, 0, 0.1f, 1);
            mOwner->SetRotation(mSeatRotation);
        }
    } else if (model->GetMotionNo(0) == MOTION_ID::CH_PSN_MEET01B) {
        if (mOwner->IsPlayer() && mOwner->GetStickLength() > 0.4f) {
            if (fabsf(atn::NormalizeAngle(mOwner->GetStickRotation().y - mOwner->GetRotation().y)) <
                (float)M_PI / 2.0f) {
                model->SetMotion(0, MOTION_ID::CH_PSN_MEET01C, 0.0f, 0, 0, 0.1f, 1);
            }
        }
    } else if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }

    return 0;
}

}  // namespace chr
