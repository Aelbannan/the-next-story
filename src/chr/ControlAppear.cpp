#include "chr/ControlAppear.h"

#include <boost/bind.hpp>

#include "chr/ControlExtern.h"

namespace chr {

ControlAppear::ControlAppear(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& offset)
    : ControlBase(owner), mStartPosition(position), mMove(offset) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_APPEAR);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, 0x2B, 1.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->SetPosition(position);
    mPrevColliEnd = mOwner->GetColliCapsule()->GetEnd();
}

int ControlAppear::Execute() {
    float move = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation(mOwner->GetRotation());
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        return 1;
    }
    atn::Vector3 start(mPrevColliEnd);
    atn::Vector3 end(mOwner->GetColliCapsule()->GetEnd());
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlaySplash(start, end, mOwner->GetCollisionRadius());
    }
    mPrevColliEnd = end;
    mOwner->ControlActionSub(move, rotation, speed, 0);
    return 0;
}

void ControlAppear::UpdateMotionCallback() {
    atn::Model* model = mOwner->GetModel();
    float rate = model->GetMotionFrame(0) / model->GetMotionEndFrame(0);
    atn::MotionBuffer& buffer = model->GetMotionBuffers()[mOwner->GetReferenceNodeNo()];
    mOwner->SetPosition(buffer.mTranslation + mStartPosition + mMove * rate);
    buffer.mTranslation.Set(0.0f, 0.0f, 0.0f);
}

boost::function<void()> ControlAppear::GetNextFunc() const {
    atn::Vector3 start(mOwner->GetPosition());
    atn::Vector3 end(start);
    start.y += 3.0f;
    end.y -= 9.0f;
    if (mOwner->IsWall(start, end) == 0) {
        return boost::bind(&CharaTask::StartDropDown, mOwner, atn::constant::VEC3_ZERO);
    } else {
        return boost::bind(&CharaTask::StartAppearEnd, mOwner, 0x2C, 0.0f);
    }
}

void ControlAppear::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

ControlAppearEnd::ControlAppearEnd(CharaTask* owner, int motionNo, float blend) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_APPEAR_END);
    mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, blend, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlAppearEnd::Execute() {
    float move = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation(mOwner->GetRotation());
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    mOwner->ControlActionSub(move, rotation, speed, 0);
    return 0;
}

boost::function<void()> ControlAppearEnd::GetNextFunc() const {
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

ControlAppearSkelton::ControlAppearSkelton(CharaTask* owner, const atn::Vector3& position)
    : ControlBase(owner), mStep(0), mTimer(0x37) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_APPEAR);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mOwner->SetVisible(0);
    mOwner->SetPosition(position);
    mOwner->mProgramAction.mStart = position;
}

int ControlAppearSkelton::Execute() {
    if (mStep == 0) {
        if (mTimer <= 0) {
            mOwner->SetVisible(1);
            atn::Model* model = mOwner->GetModel();
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, 0x2E, 1.0f, 0, 0, 0.1f, 1);
            model->SetMotionSpeed(0, -1.0f);
            model->SetMotionFrame(0, model->GetMotionEndFrame(0));
            mStep++;
        } else {
            mTimer--;
        }
    } else if (mOwner->GetModel()->GetMotionFrame(0) <= 0.0f) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        return 1;
    }
    return 0;
}

boost::function<void()> ControlAppearSkelton::GetNextFunc() const {
    if (mOwner != 0) {
        mOwner->SetVisible(1);
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

void ControlAppearSkelton::Cancel() {
    if (mOwner != 0) {
        mOwner->SetVisible(1);
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }
}

ControlAppearCoffin::ControlAppearCoffin(CharaTask* owner, const atn::Vector3& position)
    : ControlBase(owner), mTimer(0x3C) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_APPEAR);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mOwner->SetVisible(0);
    mOwner->SetPosition(position);
    mOwner->mProgramAction.mStart = position;
}

int ControlAppearCoffin::Execute() {
    if (mTimer <= 0) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mOwner->SetVisible(1);
        return 1;
    }
    mTimer--;
    return 0;
}

}  // namespace chr
