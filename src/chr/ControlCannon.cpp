#include "chr/ControlCannon.h"

#include <boost/bind.hpp>
#include <math.h>

#include "Config.h"
#include "Em208Queen.h"
#include "EnemyManager.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/MatrixUtil.h"
#include "gmk/Cannonball.h"

// 0x807C7BD0, a point relative to the queen
static const atn::Vector3 sCannonOffset(3.882f, 98.679f, 10.846f);  // 0x807C7BD0, name descriptive

namespace chr {

ControlCannonLift::ControlCannonLift(CharaTask* owner, gmk::Cannonball* ball)
    : ControlBase(owner), mBall(ball), mAimNext(true), mRequested(false), mPending(false) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CANNON_LIFT);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_THC00, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 2.0f);
    mOwner->StopMove();
}

int ControlCannonLift::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (!mOwner->HasCannonball()) {
        if (MP::Manager2::instance_ != 0) {
            bool ok = false;
            bool fail = false;
            if (!mRequested) {
                mRequested = true;
                if (mBall->GetUserPlayerId() == 0xFF) {
                    gmk::ScriptParam param;
                    param.mState = gmk::Cannonball::STATE_CARRIED;
                    param.mChara = mOwner;
                    param.mValue1 = -1;
                    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, mBall, &param);
                    mBall->SetUserPlayerId(gNetManager->GetMyId());
                } else {
                    fail = true;
                }
                mPending = true;
            } else {
                bool release = true;
                int seq = mBall->mPendingMessage;
                if (seq == -2) {
                    if (mBall->GetUserPlayerId() == gNetManager->GetMyId()) {
                        ok = true;
                    } else {
                        fail = true;
                    }
                } else if (seq != -1) {
                    int state = MP::Manager2::instance_->GetPendingState(seq);
                    if (state == 0) {
                        release = false;
                    } else if (state == 1) {
                        int* data = MP::Manager2::instance_->GetPendingData(mBall->mPendingMessage);
                        if (data != 0 && data[0] == mBall->GetId() && data[1] == mBall->GetNo()) {
                            ok = true;
                        } else {
                            fail = true;
                        }
                    } else {
                        fail = true;
                    }
                }
                if (release == true) {
                    MP::Manager2::instance_->ReleasePending(mBall->mPendingMessage);
                    mPending = false;
                }
            }
            if (fail == true) {
                mAimNext = false;
                mOwner->mCannonball = 0;
                return 1;
            }
            if (ok == true) {
                mOwner->mCannonball = mBall;
                gmk::ScriptParam param;
                param.mState = gmk::Cannonball::STATE_CARRIED;
                param.mChara = mOwner;
                mBall->ScriptTrigger(&param);
            }
        } else if (model->GetMotionFrame(0) >= 15.0f && !mOwner->HasCannonball()) {
            mOwner->mCannonball = mBall;
            gmk::ScriptParam param;
            param.mState = gmk::Cannonball::STATE_CARRIED;
            param.mChara = mOwner;
            mBall->ScriptTrigger(&param);
        }
    } else {
        if (mOwner->IsPlayer() && Config::Order()->GetKeyInput().On(CharaPadData::ACTION_CANNONBALL_AIM)) {
            mAimNext = true;
        } else {
            mAimNext = false;
        }
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 8.0f) {
        if (MP::Manager2::instance_ != 0) {
            if (mOwner->HasCannonball()) {
                return 1;
            }
        } else {
            return 1;
        }
    }
    return 0;
}

boost::function<void()> ControlCannonLift::GetNextFunc() const {
    if (mAimNext) {
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_1, "", "", 0) ControlCannonTarget(mOwner));
    }
    return ControlBase::GetNextFunc();
}

void ControlCannonLift::Cancel() {
    if (MP::Manager2::instance_ != 0 && !mOwner->HasCannonball()) {
        if (mPending == true) {
            MP::Manager2::instance_->ReleasePending(mBall->mPendingMessage);
            mPending = false;
        }
        gmk::ScriptParam param;
        param.mState = gmk::Cannonball::STATE_DROPPED;
        param.mChara = mOwner;
        param.mValue1 = -1;
        param.mPosition = mBall->GetPosition();
        param.mPosition.y += 2.0f;
        int enabled = EventHookList::GetInstance()->GetEnabled();
        EventHookList::GetInstance()->SetEnabled(1);
        EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, mBall, &param);
        EventHookList::GetInstance()->SetEnabled(enabled);
    }
}

ControlCannonThrow::ControlCannonThrow(CharaTask* owner, const atn::Vector3& target, float radius)
    : ControlBase(owner), mTargetPosition(target), mRadius(radius) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CANNON_THROW);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_THC04, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->StopMove();
}

int ControlCannonThrow::Execute() {
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= 10.0f && mOwner->HasCannonball()) {
        if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentMap() != 0 &&
            GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 3) {
            Em208Queen* queen = (Em208Queen*)EnemyManager::Order()->FindByScriptId(4);
            if (queen != 0 && queen->IsEating()) {
                atn::Vector3 pos =
                    queen->GetPosition() + sCannonOffset.GetTransformed(atn::RotMatrixY(queen->GetRotation().y));
                if ((pos - mTargetPosition).GetLength() < mRadius) {
                    gmk::ScriptParam param;
                    param.mState = gmk::Cannonball::STATE_SHOT;
                    param.mPosition = pos;
                    param.mChara = mOwner;
                    param.mValue0 = 50;
                    mOwner->GetCannonball()->ScriptTrigger(&param);
                    mOwner->mCannonball = 0;
                    return 0;
                }
            }
        }
        gmk::ScriptParam param;
        param.mState = gmk::Cannonball::STATE_THROWN;
        param.mChara = mOwner;
        param.mPosition = mTargetPosition;
        mOwner->GetCannonball()->SetUserPlayerId(0xFF);
        mOwner->GetCannonball()->ScriptTrigger(&param);
        mOwner->mCannonball = 0;
    } else if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentMap() != 0 &&
        GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
        GameTask::Order()->GetCurrentMap()->GetMapSubId() == 3) {
        Em208Queen* queen = (Em208Queen*)EnemyManager::Order()->FindByScriptId(4);
        if (queen != 0 && queen->IsEating()) {
            atn::Vector3 pos =
                queen->GetPosition() + sCannonOffset.GetTransformed(atn::RotMatrixY(queen->GetRotation().y));
            if ((pos - mTargetPosition).GetLength() < mRadius) {
                queen->mIsCannonAimed = 1;
            }
        }
    }
    return 0;
}

ControlCannonTarget::ControlCannonTarget(CharaTask* owner) : ControlMoveCursor(owner), mThrowNext(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CANNON_TARGET);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_THC03, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mCursorPosition = mOwner->GetPosition() + mOwner->GetDirection() * 30.0f;
    mRadius = mOwner->GetCannonball()->GetExplodeRadius();
    mOwner->SetSkill(0);
    mOwner->mProgramAction.mTarget = mCursorPosition;
    mOwner->mProgramAction.mRadius = mRadius;
}

int ControlCannonTarget::Execute() {
    int result = 0;
    if (mOwner->IsPlayer()) {
        bool hasQueen = false;
        ControlMoveCursor::RaisedArea param;
        if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentMap() != 0 &&
            GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 3) {
            Em208Queen* queen = (Em208Queen*)EnemyManager::Order()->FindByScriptId(4);
            if (queen != 0 && queen->IsEating()) {
                param.mPosition = queen->GetPosition();
                param.mRadius = mRadius;
                param.mHeight = sCannonOffset.y;
                hasQueen = true;
            }
        }
        if (hasQueen) {
            MoveCursor(&param, 30.0f, 450.0f, 2.0f * (float)M_PI);
        } else {
            MoveCursor(0, 30.0f, 450.0f, 2.0f * (float)M_PI);
        }
        if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentMap() != 0 &&
            GameTask::Order()->GetCurrentMap()->GetMapId() == db::DUNGEON_LIZARD_HIDEOUT &&
            GameTask::Order()->GetCurrentMap()->GetMapSubId() == 3) {
            Em208Queen* queen = (Em208Queen*)EnemyManager::Order()->FindByScriptId(4);
            if (queen != 0 && queen->IsEating()) {
                atn::Vector3 pos =
                    queen->GetPosition() + sCannonOffset.GetTransformed(atn::RotMatrixY(queen->GetRotation().y));
                if ((pos - mCursorPosition).GetLength() < mRadius) {
                    queen->mIsCannonAimed = 1;
                }
            }
        }
        if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANNONBALL_THROW)) {
            mThrowNext = 1;
            result = 1;
        } else if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANNONBALL_RELEASE)) {
            mOwner->ReleaseCannonball();
            result = 1;
        }
    }
    mOwner->SetSkill(0);
    mOwner->mProgramAction.mTarget = mCursorPosition;
    mOwner->mProgramAction.mRadius = mRadius;
    return result;
}

boost::function<void()> ControlCannonTarget::GetNextFunc() const {
    if (mThrowNext != 0) {
        return boost::bind(&CharaTask::StartCannonThrow, mOwner);
    }
    return ControlBase::GetNextFunc();
}

}  // namespace chr
