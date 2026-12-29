#include "gmk/Augur.h"
#include "CharaTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"

#include <stdlib.h>

namespace gmk {

Augur* Augur::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Augur(parent, point);
    }
    return 0;
}

Augur::Augur(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mPoint(point),
      mResultTimer(0),
      mAugurChara(0),
      mCustomer(0),
      mLastCustomer(0),
      mLastCustomerCharaId(0),
      mUnk148(0) {
    mState = 0;
    mLoadState = LOAD_STATE_FILE;
}

bool Augur::Query() {
    if (CheckCommonState() == 0) {
        mState = 2;
        mActionState = 2;
        return true;
    }
    return false;
}

void Augur::Start() {
    mPosition = mPoint->mPosition;
    mRotation.Set(0.0f, mPoint->mRotationY, 0.0f);
    atn::Vector3 offset(-7.0f, 0.0f, 6.0f);
    offset.Transform(atn::RotMatrixY(mRotation.y));
    GameScene* scene = GameTask::Order()->GetCurrentScene();
    mWaitPosition = mPosition + offset;
    mWaitRotation = mRotation;
    mWaitRotation.y = atn::NormalizeAngle(mWaitRotation.y + (float)M_PI / 2.0f);
    mMovePoint = scene->FindMovePoint(mWaitPosition, 0, 0, 0, -1.0f, 1);
    mCustomer = 0;
    mLastCustomer = 0;
    mLastCustomerCharaId = 0;
    mState = 2;
    FindAugurChara();
}

void Augur::FindAugurChara() {
    mAugurChara = NpcManager::instance_->FindByScriptId(mPoint->mIntParams[0]);
    if (mAugurChara != 0) {
        if (mAugurChara->IsDeleteRequestedTask() || !mAugurChara->IsQueriedTask() || mAugurChara->IsPausedTask()) {
            mAugurChara = 0;
        }
    }
    if (mAugurChara != 0) {
        mAugurChara->SetControlMode(CharaTask::CONTROL_MODE_AUGUR);
        mAugurChara->mPointFlags |= gs::NpcSetPoint::FLAG_NO_PUSH;
        mAugurChara->SetFlag(CharaTask::CHARA_FLAG_NO_SLIP);
        mAugurChara->SetPosition(mPosition);
        mAugurChara->SetRotation(mRotation);
        SetState(STATE_WAIT);
        mAugurChara->CalcBaseMatrix();
        mAugurChara->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
        mAugurChara->GetModel()->SetMotionBlend(0, 1.0f);
        mAugurChara->GetModel()->UpdateMotion(1);
        mAugurChara->GetModel()->CalcMatrixStack(0);
    }
}

void Augur::Execute() {
    if (mAugurChara != 0 && mAugurChara->IsDeleteRequestedTask()) {
        mAugurChara = 0;
        if (mCustomer != 0 && !mCustomer->IsDeleteRequestedTask()) {
            mCustomer->ClearAiAction(0, 1, 1, 1);
            mCustomer->ResetControl(0, 0, 0);
            if (mCustomer->IsNpc()) {
                mCustomer->GetAIData()->mIsAssigned = 0;
                mCustomer->mPointFlags &= ~gs::NpcSetPoint::FLAG_NO_PUSH;
                mCustomer->ClearFlag(CharaTask::CHARA_FLAG_NO_SLIP);
            }
            mCustomer = 0;
            mLastCustomer = 0;
            mLastCustomerCharaId = 0;
        }
        return;
    }
    if (mAugurChara == 0) {
        FindAugurChara();
        if (mAugurChara == 0) {
            return;
        }
    }
    if (mState == 1) {
        return;
    }
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - GetPosition()).GetSquareLength() > 250000.0f &&
        mActionState == STATE_WAIT) {
        return;
    }
    switch (mActionState) {
    case STATE_WAIT:
        if (mCustomer == 0) {
            mCustomer = FindNextChara(mLastCustomer);
        }
        if (mCustomer != 0) {
            SetState(STATE_CALL);
        }
        break;
    case STATE_CALL:
        if (mCustomer->mPointMove.IsStopped() != 0) {
            SetState(STATE_SIT);
        }
        break;
    case STATE_SIT: {
        mCustomer->SetPosition(mCustomer->GetPosition() + mMoveStep);
        mCustomer->SetRotation(mCustomer->GetRotation() + mRotationStep);
        atn::Model* model = mCustomer->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(STATE_TELL);
        }
        break;
    }
    case STATE_TELL: {
        if (mCustomer->IsNpc()) {
            atn::Model* model = mAugurChara->GetModel();
            if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                int r = rand() % 100;
                SetState(r > mPoint->mIntParams[1] ? STATE_RESULT_A : STATE_RESULT_B);
            }
        }
        break;
    }
    case STATE_RESULT_A:
    case STATE_RESULT_B: {
        mCustomer->SetPosition(mCustomer->GetPosition() + mMoveStep);
        mCustomer->SetRotation(mCustomer->GetRotation() + mRotationStep);
        atn::Model* model = mCustomer->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(STATE_END);
        } else {
            mResultTimer--;
        }
        break;
    }
    }
}

int Augur::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    SetState(mState);
    return mState;
}

bool Augur::IsActive() {
    return mState != 1 && mPoint->mEnable != 0;
}

CharaTask* Augur::FindNextChara(CharaTask* exclude) {
    CharaTask* result = 0;
    float maxDistSq = 0.0f;
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc == exclude) {
            continue;
        }
        if (exclude != 0 && mLastCustomerCharaId == npc->GetCharaId()) {
            continue;
        }
        if (npc->GetAIData()->mIsAssigned != 0) {
            continue;
        }
        if (npc->GetCtrlMode() != CharaTask::CONTROL_MODE_AI) {
            continue;
        }
        if (!npc->IsRunning() || npc->IsDeleteRequestedTask()) {
            continue;
        }
        bool found = false;
        for (unsigned int i = 4; i < 8; i++) {
            int id = mPoint->mIntParams[i];
            if (id == npc->GetCharaId()) {
                found = true;
                break;
            }
            if (id == 0 && i == 4) {
                found = true;
                break;
            }
        }
        if (!found) {
            continue;
        }
        if (npc->GetAIData()->mPointMove.mNow <= 0) {
            continue;
        }
        if (GameTask::instance_->GetCurrentScene()->GetNextPoint(npc->GetAIData()->mPointMove.mNow, mMovePoint) <= 0) {
            continue;
        }
        atn::Vector3 diff = npc->GetPosition() - mPosition;
        float distSq = diff.GetSquareLength();
        if (distSq < 6400.0f && distSq > maxDistSq) {
            maxDistSq = distSq;
            result = npc;
        }
    }
    return result;
}

void Augur::SetState(int state) {
    mActionState = state;
    switch (state) {
    case STATE_PLAYER:
        if (mCustomer != 0) {
            mCustomer->ClearAiAction(0, 1, 1, 1);
            mCustomer->ResetControl(0, 0, 0);
            if (mCustomer->IsNpc()) {
                mCustomer->GetAIData()->mIsAssigned = 0;
                mCustomer->mPointFlags &= ~gs::NpcSetPoint::FLAG_NO_PUSH;
                mCustomer->ClearFlag(CharaTask::CHARA_FLAG_NO_SLIP);
            }
            mCustomer = 0;
        }
        mCustomer = PlayerManager::instance_->GetCharaTop();
        SetState(STATE_SIT);
        break;
    case STATE_WAIT:
        if (mAugurChara != 0) {
            CharaTask* chara = mAugurChara;
            chara->GetModel()->SetActiveSetNum(1);
            chara->GetModel()->SetMotionWeight(0, 1.0f);
            chara->GetModel()->SetMotionSpeed(0, 1.0f);
            chara->GetModel()->SetMotion(0, MOTION_ID::CH_PCN_40_02, 0.0f, 1, 0, 0.1f, 1);
        }
        break;
    case STATE_CALL:
        mCustomer->MoveToPosition(mWaitPosition, 0, mWaitRotation.y, -1.0f);
        mCustomer->GetAIData()->mIsAssigned = 1;
        break;
    case STATE_SIT: {
        SetMotion(mCustomer->GetModel(), MOTION_ID::CH_PCN_40_03, 0);
        mMoveStep = mPosition - mCustomer->GetPosition();
        mMoveStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mRotationStep = mRotation - mCustomer->GetRotation();
        mRotationStep.x = atn::NormalizeAngle(mRotationStep.x);
        mRotationStep.y = atn::NormalizeAngle(mRotationStep.y);
        mRotationStep.z = atn::NormalizeAngle(mRotationStep.z);
        mRotationStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mCustomer->SetControlMode(CharaTask::CONTROL_MODE_AUGUR);
        mCustomer->ClearTwist();
        if (mCustomer->IsNpc()) {
            mCustomer->mPointFlags |= gs::NpcSetPoint::FLAG_NO_PUSH;
            mCustomer->SetFlag(CharaTask::CHARA_FLAG_NO_SLIP);
        }
        break;
    }
    case STATE_TELL: {
        SetMotion(mAugurChara->GetModel(), MOTION_ID::CH_PCN_40_00A, mCustomer->IsPlayer());
        SetMotion(mCustomer->GetModel(), MOTION_ID::CH_PCN_40_01A, mCustomer->IsPlayer());
        mCustomer->SetPosition(mPosition);
        mCustomer->SetRotation(mRotation);
        break;
    }
    case STATE_RESULT_A: {
        SetMotion(mAugurChara->GetModel(), MOTION_ID::CH_PCN_40_00B, 0);
        SetMotion(mCustomer->GetModel(), MOTION_ID::CH_PCN_40_01B, 0);
        atn::Vector3 offset(7.0f, 0.0f, 17.0f);
        offset.Transform(atn::RotMatrixY(mRotation.y));
        mMoveStep = offset;
        mMoveStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mRotationStep.Set(0.0f, (float)M_PI / 2.0f, 0.0f);
        mRotationStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mResultTimer = 45;
        break;
    }
    case STATE_RESULT_B: {
        SetMotion(mAugurChara->GetModel(), MOTION_ID::CH_PCN_40_00C, 0);
        SetMotion(mCustomer->GetModel(), MOTION_ID::CH_PCN_40_01C, 0);
        atn::Vector3 offset(9.0f, 0.0f, 11.0f);
        offset.Transform(atn::RotMatrixY(mRotation.y));
        mMoveStep = offset;
        mMoveStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mRotationStep.Set(0.0f, (float)M_PI / 2.0f, 0.0f);
        mRotationStep *= 1.0f / mCustomer->GetModel()->GetMotionEndFrame(0);
        mResultTimer = 120;
        break;
    }
    case STATE_END:
        mLastCustomer = mCustomer;
        mLastCustomerCharaId = mCustomer->GetCharaId();
        mCustomer->ClearAiAction(0, 1, 1, 1);
        mCustomer->ResetControl(0, 0, 0);
        if (mCustomer->IsNpc()) {
            mCustomer->GetAIData()->mIsAssigned = 0;
            mCustomer->mPointFlags &= ~gs::NpcSetPoint::FLAG_NO_PUSH;
            mCustomer->ClearFlag(CharaTask::CHARA_FLAG_NO_SLIP);
        }
        mCustomer = 0;
        SetState(STATE_WAIT);
        break;
    }
}

Augur::~Augur() {}

}  // namespace gmk
