#include "chr/ControlGrapple.h"

#include <boost/bind.hpp>
#include <math.h>
#include <stdlib.h>

#include "Config.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "MemoryTag.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/Sphere.h"

namespace chr {

ControlJumpAt::ControlJumpAt(CharaTask* owner, const atn::Vector3& position, CharaTask* target)
    : ControlBase(owner), mStartPosition(position), mTarget(target) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_JUMP_AT);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SK03B, 1.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->SetPosition(position);
}

int ControlJumpAt::Execute() {
    atn::Model* model = mOwner->GetModel();
    float rate = model->GetMotionFrame(0) / model->GetMotionEndFrame(0);
    atn::Vector3 position(atn::Lerp(mStartPosition, mTarget->GetPosition(), rate));
    mOwner->SetPosition(position);
    atn::Vector3 rotation(mTarget->GetRotation());
    rotation.y += (float)M_PI;
    mOwner->SetRotation(rotation);
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        mTarget->SetProgramControl(new (MEMORY_TAG_0, "", "", 0) ControlGrappled(mTarget, mOwner));
        return 1;
    }
    return 0;
}

boost::function<void()> ControlJumpAt::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlGrapple(mOwner, mTarget));
}

int ControlGrapple::Execute() {
    atn::Vector3 position(mHeldChara->GetPosition());
    atn::Vector3 offset(0.0f, 0.0f, 0.5f);
    offset.Transform(atn::RotMatrix('y', mHeldChara->GetRotation().y));
    position += offset;
    mOwner->SetPosition(position);
    atn::Vector3 rotation(mHeldChara->GetRotation());
    rotation.y += (float)M_PI;
    mOwner->SetRotation(rotation);
    if (mOwner->IsDead()) {
        mOwner->SetDead();
        atn::Vector3 direction(0.0f, 0.0f, -2.0f);
        direction.Transform(atn::RotMatrix('y', mHeldChara->GetRotation().y));
        mHeldChara->StartDamageReaction(direction, -1);
        return 1;
    }
    if (mHeldChara->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
        mHeldChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_GRAPPLED) {
        return 1;
    }
    return 0;
}

boost::function<void()> ControlGrapple::GetNextFunc() const {
    atn::Vector3 direction(0.0f, 0.0f, 2.0f);
    direction.Transform(atn::RotMatrixY(mHeldChara->GetRotation().y));
    return boost::bind(&CharaTask::StartKnockdown, mOwner, direction, -1, false);
}

ControlGrappled::ControlGrappled(CharaTask* owner, CharaTask* holder)
    : ControlBase(owner), mHolder(holder), mRestSwingCount(60) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GRAPPLED);
    mOwner->ClearChant();
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    if (mOwner->GetGuard() != 0) {
        mOwner->SetGuard(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMA06B03, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGrappled::Execute() {
    if (mOwner->IsPlayer()) {
        GameUI::Order()->mIsLeverShown = 1;
        if (mRestSwingCount > 0 && Config::Order()->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
            mRestSwingCount--;
        }
    } else if (rand() % 3 == 0) {
        mRestSwingCount--;
    }
    if (mRestSwingCount <= 0) {
        mHolder->SetProgramControl(new (MEMORY_TAG_0, "", "", 0) ControlGrappleThrown(mHolder, mOwner));
        return 1;
    }
    mOwner->GetStatus()->mBaseParam.mHPRecovery -= 0.1f;
    if (mOwner->GetStatus()->mHP <= 1.0f) {
        mOwner->SetDead();
        atn::Vector3 direction(0.0f, 0.0f, 2.0f);
        direction.Transform(atn::RotMatrix('y', mOwner->GetRotation().y));
        mHolder->StartDamageReaction(direction, -1);
        return 1;
    }
    if (mHolder->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
        mHolder->GetCtrlModeSub() != CharaTask::CTRL_SUB_GRAPPLE) {
        return 1;
    }
    return 0;
}

boost::function<void()> ControlGrappled::GetNextFunc() const {
    if (mOwner->GetStatus()->IsDead()) {
        atn::Vector3 direction(0.0f, 0.0f, -2.0f);
        direction.Transform(atn::RotMatrixY(mOwner->GetRotation().y));
        return boost::bind(&CharaTask::StartKnockdown, mOwner, direction, -1, false);
    }
    if (mRestSwingCount > 0) {
        atn::Vector3 direction(0.0f, 0.0f, -2.0f);
        direction.Transform(atn::RotMatrixY(mOwner->GetRotation().y));
        return boost::bind(&CharaTask::StartDamageReaction, mOwner, direction, -1);
    }
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlGrappledThrow(mOwner, mHolder));
}

int ControlGrappleThrown::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) < 112.0f) {
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y += (float)M_PI / 112.0f;
        mOwner->SetRotation(rotation);
        atn::Vector3 move(0.0f, -98.1f / (float)(Config::Order()->mFrameRate * Config::Order()->mFrameRate),
                          0.125f);
        move.Transform(atn::EulerMatrix(mOwner->GetRotation()));
        atn::ColliResult entry;
        atn::Sphere sphere = mOwner->GetColliSphere(mOwner->GetPosition());
        atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius,
                                                     atn::ColliList::QUERY_NO_CHARA,
                                   mOwner->GetColliCapsule(), 0);
        atn::Vector3 position;
        position = entry.mPosition;
        position -= mOwner->GetColliOffset();
        position.y -= sphere.mRadius;
        mOwner->SetPosition(position);
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

ControlGrappledThrow::ControlGrappledThrow(CharaTask* owner, CharaTask* holder) : ControlBase(owner), mHolder(holder) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GRAPPLED_THROW);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMA06C03, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGrappledThrow::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) < 112.0f) {
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y += (float)M_PI / 112.0f;
        mOwner->SetRotation(rotation);
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

}  // namespace chr
