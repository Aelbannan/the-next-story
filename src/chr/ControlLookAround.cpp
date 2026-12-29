#include "chr/ControlLookAround.h"

#include "Random.h"

namespace chr {

ControlLookAround::ControlLookAround(CharaTask* owner, int time) : ControlBase(owner), mTimer(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_LOOK_AROUND);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ASA00, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionFrame(0, RANDOM_RATE() * 40.0f);
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    mOwner->ClearChant();
    mOwner->SetGuard(0);
}

int ControlLookAround::Execute() {
    if (--mTimer <= 0) {
        return 1;
    }
    mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 0);
    return 0;
}

ControlLookAroundEgg::ControlLookAroundEgg(CharaTask* owner, int time) : ControlBase(owner), mTime(time) {
    atn::Model* model = owner->GetModel();
    owner->StoreActionMode(CharaTask::ACTION_MODE_ATTACK_SETUP);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SK02A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionFrame(0, RANDOM_RATE() * 40.0f);
}

int ControlLookAroundEgg::Execute() {
    mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 0);
    return 0;
}

}  // namespace chr
