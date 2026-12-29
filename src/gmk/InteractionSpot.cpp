#include "gmk/InteractionSpot.h"
#include "CharaTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"

namespace gmk {

InteractionSpot* InteractionSpot::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) InteractionSpot(parent, point);
    }
    return 0;
}

InteractionSpot::~InteractionSpot() {
}

bool InteractionSpot::Query() {
    if (CheckCommonState() == 0) {
        mState = 2;
        return true;
    }
    return false;
}

inline int InteractionSpot::GetNearestPoint(const CharaTask* chara) const {
    float squareDistance0 = (mInteractionPoints[0]->mPosition - chara->GetPosition()).GetSquareLength();
    float squareDistance1 = (mInteractionPoints[1]->mPosition - chara->GetPosition()).GetSquareLength();
    return squareDistance0 <= squareDistance1 ? 0 : 1;
}

void InteractionSpot::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    mInteractionPoints[0] = scene->FindInteractionPoint(mPoint->mIntParams[0]);
    mInteractionPoints[1] = scene->FindConnectSecond(mInteractionPoints[0]);
    if (mInteractionPoints[1] == 0) {
        mInteractionPoints[1] = scene->FindConnectFirst(mInteractionPoints[0]);
    }
    mMovePoint = scene->FindMovePoint(mInteractionPoints[0]->mPosition, 0, 0, 0, -1.0f, 1);
    SetState(0);
}

void InteractionSpot::Execute() {
    bool cancel = !IsActive();
    if (!cancel) {
        cancel = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 250000.0f;
    }
    if (cancel) {
        if (mActionState != 0) {
            SetState(11);
        }
        return;
    }

    switch (mActionState) {
    case 0:
        mStateTimer++;
        if (mPoint->mEnable != 0 && mStateTimer > mPoint->mIntParams[1]) {
            SetState(1);
        }
        break;
    case 1:
        if (mChara[0] == 0) {
            mChara[0] = FindNpc(0);
        }
        if (mChara[0] != 0) {
            mPointIndex = GetNearestPoint(mChara[0]);
            mChara[0]->MoveToPosition(mInteractionPoints[mPointIndex]->mPosition,
                                      CharaPointMove::FLAG_ANY_ROTATION | CharaPointMove::FLAG_BEGIN_WITH_POINTS,
                                      mRotation.y, 3.0f);
            mChara[0]->GetAIData()->mIsAssigned = 1;
            SetState(2);
        }
        break;
    case 2:
        if (mChara[0]->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
            SetState(11);
        } else if (mChara[0]->mPointMove.IsStopped() != 0) {
            mPointIndex = !mPointIndex;
            mChara[0]->MoveToPosition(mInteractionPoints[mPointIndex]->mPosition,
                                      CharaPointMove::FLAG_ANY_ROTATION | CharaPointMove::FLAG_BEGIN_WITH_POINTS,
                                      mRotation.y, 3.0f);
            SetState(3);
        } else {
            int nearest = GetNearestPoint(mChara[0]);
            if (mPointIndex != nearest) {
                mPointIndex = nearest;
                mChara[0]->MoveToPosition(mInteractionPoints[mPointIndex]->mPosition,
                                          CharaPointMove::FLAG_ANY_ROTATION | CharaPointMove::FLAG_BEGIN_WITH_POINTS,
                                          mRotation.y, 3.0f);
            }
        }
        break;
    case 3:
        if (mChara[0]->mPointMove.IsStopped() != 0 || mChara[0]->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
            SetState(11);
        }
        break;
    }
}

// Removed by the linker. Reconstructed from the constant 1.0f at 0x8088670C, which stands between those of Execute
// and FindNpc, and from MeetingSpot::SetCharaMotion, which stands at the same place there; the name and body are not
// proven. No other code of this file uses the 0.1f, so the linker removed it.
void InteractionSpot::SetCharaMotion(int index, int motionNo, float blend, int loop) {
    mChara[index]->SetControlMode(CharaTask::CONTROL_MODE_MOTION);
    mChara[index]->GetModel()->SetActiveSetNum(1);
    mChara[index]->GetModel()->SetMotionWeight(0, 1.0f);
    mChara[index]->GetModel()->SetMotionSpeed(0, 1.0f);
    mChara[index]->GetModel()->SetMotion(0, motionNo, blend, loop, 0, 0.1f, 1);
}

CharaTask* InteractionSpot::FindNpc(CharaTask* exclude) {
    float bestDistSq = 2500.0f;
    CharaTask* best = 0;
    GameScene* scene = GameTask::instance_->GetCurrentScene();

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
        if (scene->GetNextPoint(npc->GetAIData()->mPointMove.mNow, mMovePoint) <= 0) {
            continue;
        }
        int nearest = GetNearestPoint(npc);
        atn::Vector3 diff = mInteractionPoints[nearest]->mPosition - npc->GetPosition();
        float distSq = diff.GetSquareLength();
        if (distSq < 22500.0f && distSq > bestDistSq) {
            diff.Normalize();
            atn::Vector3 dir = npc->GetDirection();
            if (diff.Dot(dir) > 0.70710677f) {
                bestDistSq = distSq;
                best = npc;
            }
        }
    }
    return best;
}

void InteractionSpot::SetState(int state) {
    mActionState = state;
    mStateTimer = 0;

    switch (state) {
    case 11:
        for (int i = 0; i < 2; i++) {
            if (mChara[i] != 0) {
                mChara[i]->ClearAiAction(0, 1, 1, 1);
                if (mChara[i]->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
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

void InteractionSpot::Draw() {
}

int InteractionSpot::ScriptTrigger(ScriptParam* param) {
    int state;

    if (param == 0) {
        return 0;
    }
    state = param->mState;
    if (state == 1 || state == 2) {
        mState = state;
    }
    return mState;
}

bool InteractionSpot::IsActive() {
    bool isActive;

    isActive = false;
    if (mState == 2 && mPoint->mEnable != 0) {
        isActive = true;
    }
    return isActive;
}

} // namespace gmk
