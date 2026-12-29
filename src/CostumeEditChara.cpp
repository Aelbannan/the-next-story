#include "CostumeEditChara.h"

#include "CharaTask.h"
#include "EquipItemData.h"
#include "Event/Actor.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "Protector.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"

CostumeEditChara* CostumeEditChara::SetTask(atn::Task* parent, CharaTask* chara, int playerType) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) CostumeEditChara(parent, chara, playerType);
    }
    return 0;
}

CostumeEditChara::CostumeEditChara(atn::Task* parent, CharaTask* chara, int playerType)
    : atn::Task(parent),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mScale(1.0f, 1.0f, 1.0f),
      mShadowModel(1, 32),
      mFaceLayout(0) {
    mPlayerType = playerType;
    mOffsetTarget = atn::constant::VEC3_ZERO;
    mMoveTarget = atn::constant::VEC3_ZERO;
    mMovePosition = atn::constant::VEC3_ZERO;
    mOffset = mOffsetTarget;
    mChara = chara;
    mMatrix.SetIdentity();
    if (mChara == 0) {
        mFaceLayout = atn::D2A_TaskInstanceBase<32, 8>::SetTask(this, "data/d2anime/equip_face.d2a");
        mFaceLayout->SetTaskPause(1);
    }
    mShadowModel.LoadRequest("/map/cosedit/hk_shadow1.model", 0);
}

CostumeEditChara::~CostumeEditChara() {}

bool CostumeEditChara::Query() {
    if (IsChildTaskAllQueried()) {
        if (mChara != 0) {
            mChara->GetModel()->SetActiveSetNum(1);
            mChara->GetModel()->SetMotionWeight(0, 1.0f);
            mChara->GetModel()->SetMotionSpeed(0, 1.0f);
            mChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 1, 0, 0.1f, 1);
            mChara->GetModel()->SetMatrix(mMatrix);
            mChara->GetModel()->UpdateMotion(1);
            mChara->UpdateEquipModels(
                (atn::RenderManager::instance_->GetCamera().GetPosition() - atn::GetTranslation(mMatrix))
                    .GetSquareLength());
            mChara->GetModel()->CalcMatrixStack(0);
            mChara->SetBrightness(0);
            mChara->ClearUpperRandomMotion();
            mChara->ClearTwist();
            mChara->GetSightControl().ClearTarget(1.0f);
            mChara->GetSightControl().Update();
        }
        if (mFaceLayout != 0) {
            mFaceLayout->SetTaskPause(0);
            mFaceLayout->SetStep(-2.0f);
            mFaceLayout->SetLoop(0);
            mFaceLayout->SetTimer(0.0f);
            mFaceLayout->FreezeTask();
        }
        return true;
    }
    return false;
}

void CostumeEditChara::Execute() {
    mOffset = atn::Lerp(mOffset, mOffsetTarget, 0.3f);
    mMovePosition = atn::Lerp(mMovePosition, mMoveTarget, 0.3f);
    mPosition = mMovePosition + mOffset;
    if (mChara != 0) {
        mMatrix = atn::TransMatrix(mPosition);
        mMatrix.RotateYXZ(mRotation);
        mMatrix.Scale(mScale);
        mChara->GetModel()->SetMatrix(mMatrix);
        mChara->GetModel()->ResetLodNo();
        mChara->GetModel()->UpdateMotion(1);
        mChara->GetModel()->CalcMatrixStack(0);
        mChara->UpdateEquipModels(
            (atn::RenderManager::instance_->GetCamera().GetPosition() - atn::GetTranslation(mMatrix))
                .GetSquareLength());
        if (!mShadowModel.IsLoading()) {
            mShadowModel.SetMatrix(mMatrix);
            mShadowModel.CalcMatrixStack(0);
        }
        if (!IsAtTarget() || mVisible == 0) {
            mChara->StopProtectorEffects(0);
        }
    }
    if (mFaceLayout != 0) {
        if (IsAtTarget() && mVisible != 0) {
            mFaceLayout->SetStep(2.0f);
        } else {
            mFaceLayout->SetStep(-2.0f);
        }
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(mPosition);
        screen.y = 220.0f;
        atn::Vector2 ofs = MenuCommonTask::GetInstance()->mEquipFaceOfs;
        atn::Vector2 scl = MenuCommonTask::GetInstance()->mEquipFaceScl;
        mFaceLayout->SetVariablePos("BasePos", screen.x + ofs.x, 0);
        mFaceLayout->SetVariablePos("BasePos", screen.y + ofs.y, 1);
        mFaceLayout->SetVariablePos("BasePos", scl.x, 2);
        mFaceLayout->SetVariablePos("BasePos", scl.y, 3);
        SetFaceTexture(mFaceLayout, mPlayerType, 4, 2);
        if (!mShadowModel.IsLoading()) {
            atn::Matrix3x4 mtx;
            mtx.SetIdentity();
            mtx.SetTranslation(mMoveTarget);
            mShadowModel.SetMatrix(mtx);
            mShadowModel.CalcMatrixStack(0);
        }
    }
}

void CostumeEditChara::Draw() {
    if (mVisible != 0) {
        if (mChara != 0) {
            mChara->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
            for (unsigned int i = 0; i < Event::Actor::GetProtectorPartNum(); i++) {
                if (mChara->mProtectorParts.begin()[i] != 0) {
                    mChara->mProtectorParts.begin()[i]->GetModel()->ClearAttribute(
                        atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
                }
            }
            mChara->GetModel()->SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
            mChara->GetModel()->DrawRegister();
            boost::array<Protector*, 8>& parts = mChara->mProtectorParts;
            for (unsigned int i = 0; i < 8; i++) {
                Protector* part = parts[i];
                if (part != 0 && mChara->IsPartVisible(i)) {
                    part->DrawModel();
                }
            }
            for (unsigned int i = 0; i < 4; i++) {
                EquipItemData* equip = mChara->GetProtectorItem(i);
                if (equip != 0 && equip->IsVisible()) {
                    equip->refresh();
                }
            }
        }
        if (!mShadowModel.IsLoading()) {
            mShadowModel.DrawRegister();
        }
    }
    if (mFaceLayout != 0) {
        if (mVisible != 0) {
            mFaceLayout->MeltTask();
        } else {
            mFaceLayout->FreezeTask();
        }
    }
}

void CostumeEditChara::End() {}

void CostumeEditChara::SetMoveTarget(atn::Vector3 position) {
    mMoveTarget = position;
}

void CostumeEditChara::SetPosition(atn::Vector3 position) {
    mMovePosition = position;
    mMoveTarget = position;
}

void CostumeEditChara::SetRotation(atn::Vector3 rotation) {
    mRotation = rotation;
}

bool CostumeEditChara::IsAtTarget() {
    return (mMovePosition - mMoveTarget).GetSquareLength() < 900.0f;
}

void CostumeEditChara::Show(atn::Vector3 rotation, atn::Vector3 scale) {
    SetTaskPause(0);
    if (mChara != 0) {
        mRotation = rotation;
        mScale = scale;
        mChara->GetModel()->SetActiveSetNum(1);
        mChara->GetModel()->SetMotionWeight(0, 1.0f);
        mChara->GetModel()->SetMotionSpeed(0, 0.0f);
        mChara->GetModel()->SetMotion(0, MOTION_ID::CH_PSN_RAND02, 0.0f, 0, 1, 0.1f, 1);
    }
}

void CostumeEditChara::StartWalk(atn::Vector3 position, atn::Vector3 target) {
    SetTaskPause(0);
    MeltTask();
    SetMovePosition(position);
    SetMoveTarget(target);
    if (mChara != 0) {
        mChara->GetModel()->SetMotionSpeed(0, 1.0f);
        mChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTN00, 1.0f, 1, 1, 0.1f, 1);
    }
}
