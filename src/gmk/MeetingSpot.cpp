#include "gmk/MeetingSpot.h"
#include "CharaTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include <math.h>

namespace gmk {

MeetingSpot* MeetingSpot::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MeetingSpot(parent, point);
    }
    return 0;
}

bool MeetingSpot::Query() {
    if (CheckCommonState() == 0) {
        mState = 2;
        return true;
    }
    return false;
}

void MeetingSpot::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    if (mPoint->mIntParams[3] == 1 || mPoint->mIntParams[3] == 4) {
        mRotation.y = atn::NormalizeAngle((float)M_PI + mRotation.y);
    }
    mMovePoint = GameTask::instance_->GetCurrentScene()->FindMovePoint(mPosition, 0, 0, 0, -1.0f, 1);
    SetState(0);
}

void MeetingSpot::Execute() {
    bool cancel = !IsActive();
    if (!cancel) {
        cancel = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 250000.0f;
    }
    if (!cancel && mPoint->mIntParams[3] == 1 && mActionState < 7) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            player->GetCtrlModeSub() == CharaTask::CTRL_SUB_SITTING) {
            atn::Vector3 pos = player->GetPosition();
            if ((pos - mPosition).GetSquareLengthXZ() < 49.0f) {
                cancel = true;
            }
        }
    }
    if (cancel) {
        if (mActionState != 0) {
            SetState(10);
        }
        return;
    }

    for (int i = 0; i < 2; i++) {
        if (mChara[i] != 0) {
            if ((mChara[i]->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                 mChara[i]->GetCtrlModeSub() == CharaTask::CTRL_SUB_PUSHED_DOWN) ||
                mChara[i]->IsSlipping()) {
                switch (mActionState) {
                case 3:
                case 4:
                    SetState(10);
                    return;
                case 5:
                    if (i == 0) {
                        SetState(10);
                    }
                    return;
                case 6:
                case 7:
                    SetState(10);
                    return;
                case 8:
                case 9:
                    SetState(10);
                    return;
                }
            }
        }
    }

    switch (mActionState) {
    case 0:
        mStateTimer++;
        if (mPoint->mEnable != 0 && mStateTimer > mPoint->mIntParams[0]) {
            SetState(1);
        }
        break;
    case 1:
        if (mChara[0] == 0) {
            mChara[0] = FindNpc(0);
        }
        if (mChara[0] != 0) {
            mChara[0]->MoveToPosition(mPosition, 0, mRotation.y, -1.0f);
            mChara[0]->GetAIData()->mIsAssigned = 1;
            SetState(2);
        }
        break;
    case 2:
        if (mChara[0]->mPointMove.IsStopped() != 0) {
            SetState(3);
        }
        break;
    case 3: {
        atn::Model* model = mChara[0]->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(4);
        }
        break;
    }
    case 4:
        if (mChara[1] == 0) {
            mChara[1] = FindNpc(mChara[0]);
        }
        if (mChara[1] != 0) {
            atn::Vector3 offset;
            float rotY;
            switch (mPoint->mIntParams[3]) {
            case 2:
            case 3:
                offset.Set(15.0f, 0.0f, 0.0f);
                rotY = mRotation.y;
                break;
            case 1:
                offset.Set(-15.0f, 0.0f, 0.0f);
                rotY = mRotation.y;
                break;
            case 4:
                offset.Set(0.0f, 0.0f, -15.0f);
                rotY = mRotation.y;
                break;
            default:
                offset.Set(0.0f, 0.0f, 15.0f);
                rotY = atn::NormalizeAngle((float)M_PI + mRotation.y);
                break;
            }
            offset.Transform(atn::RotMatrixY(mRotation.y));
            mChara[1]->MoveToPosition(mPosition + offset, 0, rotY, -1.0f);
            mChara[1]->GetAIData()->mIsAssigned = 1;
            SetState(5);
        } else {
            mStateTimer++;
            if (mStateTimer > 900) {
                SetState(9);
            }
        }
        break;
    case 5:
        if (mChara[1]->mPointMove.IsStopped() != 0) {
            SetState(6);
        } else {
            mStateTimer++;
            if (mStateTimer > 900) {
                SetState(9);
            }
        }
        break;
    case 6: {
        atn::Model* model = mChara[1]->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(7);
        }
        break;
    }
    case 7:
        mStateTimer++;
        if (mStateTimer > mPoint->mIntParams[1]) {
            if (mPoint->mIntParams[1] != 0 || mStateTimer > 300) {
                SetState(8);
            }
        }
        break;
    case 8: {
        atn::Model* model = mChara[1]->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(9);
        }
        break;
    }
    case 9: {
        atn::Model* model = mChara[0]->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            SetState(10);
        }
        break;
    }
    }
}

void MeetingSpot::SetCharaMotion(int index, int motionNo, float blend, int loop) {
    mChara[index]->SetControlMode(CharaTask::CONTROL_MODE_MOTION);
    mChara[index]->GetModel()->SetActiveSetNum(1);
    mChara[index]->GetModel()->SetMotionWeight(0, 1.0f);
    mChara[index]->GetModel()->SetMotionSpeed(0, 1.0f);
    mChara[index]->GetModel()->SetMotion(0, motionNo, blend, loop, 0, 0.1f, 1);
}

CharaTask* MeetingSpot::FindNpc(CharaTask* exclude) {
    float maxDistSq = 6400.0f;
    float bestDistSq = 0.0f;
    CharaTask* best = 0;

    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc == exclude) {
            continue;
        }
        if (exclude != 0 && npc->GetCharaId() == exclude->GetCharaId()) {
            continue;
        }
        if (npc == mLastChara[0] || npc == mLastChara[1]) {
            continue;
        }
        if (npc->GetAIData()->mIsAssigned) {
            continue;
        }
        if (npc->GetCtrlMode() != CharaTask::CONTROL_MODE_AI) {
            continue;
        }
        if (!npc->IsRunning() || npc->IsDeleteRequestedTask()) {
            continue;
        }
        bool matched = false;
        for (unsigned int i = 4; i < 8; i++) {
            int id = mPoint->mIntParams[i];
            if (id == npc->GetCharaId()) {
                matched = true;
                break;
            }
            if (id == 0 && i == 4) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            continue;
        }
        if (npc->GetAIData()->mPointMove.mNow <= 0) {
            continue;
        }
        if (GameTask::instance_->GetCurrentScene()->GetNextPoint(npc->GetAIData()->mPointMove.mNow, mMovePoint) <= 0) {
            continue;
        }
        float distSq = (npc->GetPosition() - mPosition).GetSquareLength();
        if (distSq < maxDistSq && distSq > bestDistSq) {
            bestDistSq = distSq;
            best = npc;
        }
    }
    return best;
}

void MeetingSpot::SetState(int state) {
    mActionState = state;
    mStateTimer = 0;

    switch (state) {
    case 3:
        switch (mPoint->mIntParams[3]) {
        case 0:
        case 2:
            SetState(4);
            break;
        case 1:
            SetCharaMotion(0, MOTION_ID::CH_PSN_MEET01A, 0.0f, 0);
            break;
        case 3:
            SetCharaMotion(0, MOTION_ID::CH_PSN_MEET03A, 0.0f, 0);
            break;
        case 4:
            SetCharaMotion(0, MOTION_ID::CH_PSN_MEET04A, 0.0f, 0);
            break;
        }
        break;
    case 4:
        if (mPoint->mIntParams[2] > 1) {
            switch (mPoint->mIntParams[3]) {
            case 0:
                SetCharaMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1);
                break;
            case 2:
                SetCharaMotion(0, MOTION_ID::CH_WTN00, 0.0f, 1);
                break;
            case 1: {
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET01B, 1.0f, 1);
                atn::Vector3 rot;
                rot = mChara[0]->GetRotation();
                rot.y = atn::NormalizeAngle((float)M_PI + rot.y);
                mChara[0]->SetRotation(rot);
                break;
            }
            case 3:
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET03B, 0.0f, 1);
                break;
            case 4: {
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET04B, 1.0f, 1);
                atn::Vector3 rot;
                rot = mChara[0]->GetRotation();
                rot.y = atn::NormalizeAngle((float)M_PI + rot.y);
                mChara[0]->SetRotation(rot);
                break;
            }
            }
        } else {
            SetState(7);
        }
        break;
    case 6:
        switch (mPoint->mIntParams[3]) {
        case 0:
        case 2:
        case 4:
            SetState(7);
            break;
        case 1:
            SetCharaMotion(1, MOTION_ID::CH_PSN_MEET01A, 0.0f, 0);
            break;
        case 3:
            SetCharaMotion(1, MOTION_ID::CH_PSN_MEET03A, 0.0f, 0);
            break;
        }
        break;
    case 7:
        for (int i = 0; i < 2; i++) {
            if (mChara[i] != 0) {
                switch (mPoint->mIntParams[3]) {
                case 0:
                    if (mPoint->mIntParams[2] == 1) {
                        SetCharaMotion(i, MOTION_ID::CH_PSN_MEET00B, 0.0f, 1);
                    } else {
                        SetCharaMotion(i, i == 0 ? MOTION_ID::CH_PSN_MEET00D : MOTION_ID::CH_PSN_MEET00E, 0.0f, 1);
                    }
                    break;
                case 2:
                    SetCharaMotion(i, MOTION_ID::CH_PSN_MEET02B, 0.0f, 1);
                    break;
                case 1:
                    SetCharaMotion(i, i == 0 ? MOTION_ID::CH_PSN_MEET01D : MOTION_ID::CH_PSN_MEET01E, 0.0f, 0);
                    if (i == 1) {
                        atn::Vector3 rot = mChara[0]->GetRotation();
                        rot.y = atn::NormalizeAngle((float)M_PI + rot.y);
                        mChara[i]->SetRotation(rot);
                    }
                    break;
                case 3:
                    SetCharaMotion(i, MOTION_ID::CH_PSN_MEET03B, 0.0f, 0);
                    break;
                case 4:
                    if (i == 1) {
                        SetCharaMotion(i, MOTION_ID::CH_PSN_MEET00D, 0.0f, 0);
                    }
                    break;
                }
            }
        }
        break;
    case 8:
        if (mChara[1] != 0) {
            switch (mPoint->mIntParams[3]) {
            case 0:
            case 2:
            case 4:
                SetState(9);
                break;
            case 1:
                SetCharaMotion(1, MOTION_ID::CH_PSN_MEET01C, 0.0f, 0);
                break;
            case 3:
                SetCharaMotion(1, MOTION_ID::CH_PSN_MEET03C, 0.0f, 0);
                break;
            }
        } else {
            SetState(9);
        }
        break;
    case 9:
        if (mChara[0] != 0) {
            switch (mPoint->mIntParams[3]) {
            case 0:
            case 2:
                SetState(10);
                break;
            case 1:
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET01C, 0.0f, 0);
                break;
            case 3:
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET03C, 0.0f, 0);
                break;
            case 4:
                SetCharaMotion(0, MOTION_ID::CH_PSN_MEET04C, 0.0f, 0);
                break;
            }
        } else {
            SetState(10);
        }
        break;
    case 10:
        for (int i = 0; i < 2; i++) {
            if (mChara[i] != 0) {
                mChara[i]->ClearAiAction(0, 1, 1, 1);
                if ((mChara[i]->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                     mChara[i]->GetCtrlModeSub() == CharaTask::CTRL_SUB_PUSHED_DOWN) ||
                    mChara[i]->IsSlipping()) {
                    if (mChara[i]->IsPlayer()) {
                        mChara[i]->mPrevCtrlMode = CharaTask::CONTROL_MODE_PLAYER;
                    } else {
                        mChara[i]->mPrevCtrlMode = CharaTask::CONTROL_MODE_AI;
                    }
                } else {
                    mChara[i]->ResetControl(0, 0, 0);
                }
                mChara[i]->GetAIData()->mIsAssigned = 0;
            }
            mLastChara[i] = mChara[i];
            mChara[i] = 0;
        }
        SetState(0);
        break;
    }
}

void MeetingSpot::Draw() {}

int MeetingSpot::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 1:
    case 2:
        mState = param->mState;
        break;
    }
    return mState;
}

bool MeetingSpot::IsActive() {
    return mState == 2 && mPoint->mEnable != 0;
}

MeetingSpot::~MeetingSpot() {}

}  // namespace gmk
