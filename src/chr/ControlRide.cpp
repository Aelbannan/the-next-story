#include "chr/ControlRide.h"

#include <boost/bind.hpp>

#include "MemoryTag.h"

namespace chr {

int ControlRide::Execute() {
    int result = 0;
    switch (mStep) {
    case 0:
        mStep = 1;
        break;
    case 2:
        result = 1;
        break;
    }
    if (mBeast != 0 && mBeast->IsPlayer() && mBeast->GetAIData()->mBattleMode == 0) {
        mOwner->SetSeatChara(0);
        mOwner->mAttachMatrix = 0;
        return 1;
    }
    return result;
}

void ControlRide::Cancel() {
    mOwner->SetSeatChara(0);
    mOwner->mAttachMatrix = 0;
}

ControlRideBeast::ControlRideBeast(CharaTask* owner, CharaTask* beast)
    : ControlBase(owner), mRider(owner), mBeast(beast) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RIDE_BEAST);
    mRider->GetModel()->SetActiveSetNum(1);
    mRider->GetModel()->SetMotionWeight(0, 1.0f);
    mRider->GetModel()->SetMotionSpeed(0, 1.0f);
    mRider->GetModel()->SetMotion(0, MOTION_ID::CH_RIDE_ASS_16, 0.0f, 0, 0, 0.1f, 1);
    mStartPosition = mRider->GetPosition();
    mSeatPosition = mBeast->GetModel()->GetNodeMatrix("seatpoint")->GetTranslation();
    mStartRotation = mRider->GetRotation();
    mBeastRotation = mBeast->GetRotation();
}

int ControlRideBeast::Execute() {
    if (mRider->GetModel()->GetMotionFrame(0) < mRider->GetModel()->GetMotionEndFrame(0)) {
        atn::Model* model = mRider->GetModel();
        float rate;
        if (0.0f == model->GetMotionFrame(0)) {
            rate = 0.0f;
        } else {
            rate = model->GetMotionFrame(0) / model->GetMotionEndFrame(0);
        }
        atn::Vector3 diff = mSeatPosition - mStartPosition;
        float dist = diff.GetLength();
        dist *= rate;
        diff.Normalize();
        mRider->SetPosition(mStartPosition + diff * dist);
        atn::Vector3 rot = mBeastRotation - mStartRotation;
        rot *= rate;
        mRider->SetRotation(mStartRotation + rot);
        return 0;
    }
    return 1;
}

void ControlRideBeast::Cancel() {
    mOwner->SetSeatChara(0);
    mOwner->mAttachMatrix = 0;
}

boost::function<void()> ControlRideBeast::GetNextFunc() const {
    if (mBeast != 0 && mBeast->GetAIData()->mBattleMode == 0) {
        return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlRide(mOwner, mBeast));
}

}  // namespace chr
