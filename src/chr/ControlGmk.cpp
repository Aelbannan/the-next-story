#include "chr/ControlGmk.h"

#include <cmath>
#include <float.h>

#include <boost/bind.hpp>

#include "GameVoice.h"
#include "GimmickCommon.h"
#include "Np131LivingArmor.h"
#include "atn/MatrixUtil.h"
#include "revolution/mtx.h"

namespace chr {

ControlGmkCoffinOpening::ControlGmkCoffinOpening(CharaTask* owner, const atn::Vector3& position, float angle)
    : ControlBase(owner), mStep(0) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_COFFIN_OPENING);
    mOwner->SetPosition(position);
    mOwner->SetRotation(atn::Vector3(0.0f, angle, 0.0f));
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_ACS01A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGmkCoffinOpening::Execute() {
    if (mStep == 0) {
        atn::Model* model = mOwner->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, MOTION_ID::CH_ACS01B, 0.0f, 1, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
            mStep = 1;
        }
    }
    return 0;
}

ControlGmkCoffinOpen::ControlGmkCoffinOpen(CharaTask* owner, const atn::Vector3& position, float angle, int hasEnemy)
    : ControlBase(owner) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_COFFIN_OPEN);
    mOwner->SetPosition(position);
    mOwner->SetRotation(atn::Vector3(0.0f, angle, 0.0f));
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    if (hasEnemy != 0) {
        model->SetMotion(0, MOTION_ID::CH_ACS01C_02, 0.0f, 0, 0, 0.1f, 1);
    } else {
        model->SetMotion(0, MOTION_ID::CH_ACS01C_01, 0.0f, 0, 0, 0.1f, 1);
    }
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGmkCoffinOpen::Execute() {
    atn::Model* model = mOwner->GetModel();
    return model->GetMotionFrame(0) >= model->GetMotionEndFrame(0);
}

ControlGmkCoffinGetUp::ControlGmkCoffinGetUp(CharaTask* owner, const atn::Vector3& position,
                                             const atn::Vector3& rotation)
    : ControlBase(owner), mTimer(60), mStep(0) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_COFFIN_GET_UP);
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    if (mOwner->IsEnemy()) {
        model->SetMotion(0, MOTION_ID::CH_ACS01_02, 1.0f, 0, 0, 0.1f, 1);
    } else {
        model->SetMotion(0, MOTION_ID::CH_ACS01_01, 1.0f, 0, 0, 0.1f, 1);
    }
    model->SetMotionSpeed(0, 0.0f);
    mOwner->SetPosition(position);
    mOwner->SetRotation(rotation);
    mOwner->Update();
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_CLIMB_OVER_LAND, 0, 1.0f, 10.0f);
    }
}

int ControlGmkCoffinGetUp::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (mStep == 0) {
        mTimer--;
        if (mTimer < 0) {
            if (mOwner->IsEnemy()) {
                model->SetMotionSpeed(0, 1.0f);
            } else {
                model->SetMotionSpeed(0, 0.7f);
            }
            mStep = 1;
        }
    } else if (mStep == 1) {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
            mOwner->ClearAiAction(0, 1, 1, 1);
            atn::Model* model2 = mOwner->GetModel();
            model2->SetActiveSetNum(1);
            model2->SetMotionWeight(0, 1.0f);
            model2->SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 0, 0, 0.1f, 1);
            model2->SetMotionSpeed(0, 1.0f);
            atn::Vector3 offset(-16.0f, 0.0f, -18.0f);
            atn::Matrix3x4 matrix = atn::RotMatrix('y', mOwner->GetRotation().y);
            offset.Transform(matrix);
            atn::Vector3 position = mOwner->GetPosition() + offset;
            mOwner->SetPosition(position);
            mOwner->Update();
            return 1;
        } else if (model->GetMotionFrame(0) >= 3.0f) {
            atn::Vector3 position;
            position = mOwner->GetPosition();
            position.y = atn::Lerp(position.y, -0.5f, 0.25f);
            mOwner->SetPosition(position);
        }
    }
    return 0;
}

ControlGmkTrapBat::ControlGmkTrapBat(CharaTask* owner, float damage) : ControlBase(owner), mDamage(damage) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_TRAP_BAT);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_DMN01, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGmkTrapBat::Execute() {
    mOwner->GetStatus()->mBaseParam.mHPRecovery -= mDamage;
    if (mOwner->GetStatus()->mHP <= 2.0f) {
        mOwner->SetDead();
        return 1;
    }
    return 0;
}

boost::function<void()> ControlGmkTrapBat::GetNextFunc() const {
    if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        atn::Vector3 direction(0.0f, 0.0f, -0.01f);
        atn::Matrix3x4 matrix = atn::RotMatrix('y', mOwner->GetRotation().y);
        direction.Transform(matrix);
        return boost::bind(&CharaTask::StartKnockdown, mOwner, direction, -1, false);
    }
    return ControlBase::GetNextFunc();
}

ControlGmkBreakArmor::ControlGmkBreakArmor(CharaTask* owner, GimmickCommon* gimmick, Np131LivingArmor* armor)
    : ControlBase(owner), mGimmick(gimmick), mArmor(armor) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_BREAK_ARMOR);
    if (mGimmick != 0) {
        atn::Vector3 direction = mGimmick->GetPosition() - mOwner->GetPosition();
        atn::Vector3 rotation;
        rotation = mOwner->GetRotation();
        rotation.y = atn::GetRotationFromDirection(direction).y;
        mOwner->SetRotation(rotation);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->IsHidingAtSide()) {
        mOwner->EndHideSide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_WTA02_01, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlGmkBreakArmor::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    if (fabsf(model->GetMotionFrame(0) - 18.0f) < FLT_EPSILON) {
        if (mArmor != 0) {
            mArmor->PlayGimmickEffect(mGimmick);
        }
    } else if (fabsf(model->GetMotionFrame(0) - 20.0f) < FLT_EPSILON) {
        if (mGimmick != 0) {
            mGimmick->SetGimmickState(1);
        }
    }
    return 0;
}

}  // namespace chr
