#include "chr/ControlChase.h"

#include <boost/bind.hpp>
#include <math.h>

#include "ChaseManager.h"
#include "Config.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/MatrixUtil.h"
#include "GameCamera.h"

namespace chr {

ControlChaseCaught::ControlChaseCaught(CharaTask* owner, CharaTask* chaser, int releaseSwingCount, int time)
    : ControlBase(owner), mChaser(chaser), mReleaseSwingCount(releaseSwingCount), mCapturedTime(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_CAUGHT);
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_PMN_12A_00, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlChaseCaught::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    atn::Vector3 position(mChaser->GetPosition() + mChaser->GetDirection() * 5.0f);
    mOwner->SetPosition(atn::Lerp(mOwner->GetPosition(), position, 0.2f));
    atn::Vector3 rotation(0.0f, atn::NormalizeAngle(mChaser->GetRotation().y - mOwner->GetRotation().y), 0.0f);
    mOwner->SetRotation(mOwner->GetRotation() + rotation * 0.2f);
    return result;
}

boost::function<void()> ControlChaseCaught::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0)
                           ControlChaseHeld(mOwner, mChaser, mReleaseSwingCount, mCapturedTime));
}

ControlChaseHeld::ControlChaseHeld(CharaTask* owner, CharaTask* chaser, int releaseSwingCount, int time)
    : ControlBase(owner), mChaser(chaser), mReleaseSwingCount(releaseSwingCount), mTimer(time), mSwingCount(0) {
    mOwner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_HELD);
    mOwner->ClearChant();
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_PMN_12B_00, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mUnk18 = 30;
    mUnk1C = 90;
}

int ControlChaseHeld::Execute() {
    mOwner->SetPosition(mChaser->GetPosition() + mChaser->GetDirection() * 5.0f);
    mOwner->SetRotation(mChaser->GetRotation());
    if (mOwner->IsPlayer() || mOwner->IsFriend()) {
        if (mReleaseSwingCount > 0) {
            GameUI::Order()->mIsLeverShown = 1;
            if (Config::Order()->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
                mSwingCount++;
            }
            if (mSwingCount >= mReleaseSwingCount) {
                return 1;
            }
        }
    }
    if (--mTimer <= 0) {
        return 1;
    }
    int interval = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_RETRY) ? 18 : 12;
    if (mTimer % interval == 0 && !mOwner->IsEnemy()) {
        CharaStatus* status = mOwner->GetStatus();
        status->ApplyDamage(status->GetMaxHP() * Config::Order()->mChase.mCatchDamage, 0, 0);
    }
    return 0;
}

boost::function<void()> ControlChaseHeld::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlChaseRelease(mOwner));
}

int ControlChaseRelease::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 8.0f) {
        result = 1;
    }
    mOwner->MoveWithTurn(0.0f, mOwner->GetRotation(), 1.0f, 0);
    return result;
}

boost::function<void()> ControlChaseRelease::GetNextFunc() const {
    if (!mOwner->IsPlayer()) {
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlChaseFollow(mOwner));
    }
    return ControlBase::GetNextFunc();
}

ControlChaseAssist::ControlChaseAssist(CharaTask* owner) : ControlBase(owner), mArrived(false), mMoveTime(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_ASSIST);
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    mOwner->SetAttachMatrix(0);
}

int ControlChaseAssist::Execute() {
    PlayerTask* player = ChaseManager::GetInstance()->GetFoundPlayer();
    if (ChaseManager::GetInstance()->GetState() != ChaseManager::STATE_FOUND || player == 0) {
        return 1;
    }
    if (!mArrived) {
        atn::Vector3 position(player->GetPosition() +
                              player->GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * 8.0f);
        atn::Vector3 direction(position - mOwner->GetPosition());
        float squareLength = direction.GetSquareLength();
        mMoveTime++;
        atn::Model* model = mOwner->GetModel();
        if (squareLength <= 25.0f || mMoveTime > 30) {
            mArrived = true;
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, MOTION_ID::CH_PSN00_08, 0.0f, 1, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
            direction = player->GetPosition() - mOwner->GetPosition();
            direction.y = 0.0f;
            mOwner->SetRotation(atn::GetRotationFromDirection(direction));
        } else {
            atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_RUN), 0.0f, 1, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
            mOwner->ControlActionSub(1.0f, rotation, 1.5f, 1);
        }
    }
    return 0;
}

boost::function<void()> ControlChaseAssist::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlChaseRelease(mOwner));
}

ControlChaseFollow::ControlChaseFollow(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_FOLLOW);
    mOwner->SetAttachMatrix(0);
}

int ControlChaseFollow::Execute() {
    if (ChaseManager::GetInstance()->GetState() == ChaseManager::STATE_STOPPED) {
        return 1;
    }
    PlayerTask* player = PlayerManager::Order()->GetCharaTop();
    atn::Vector3 position(player->GetPosition());
    atn::Vector3 target(position);
    // Point behind the player; the result is not used.
    float angle = -(float)M_PI * 0.75f + player->GetRotation().y;
    atn::Vector3 back(atn::Vector3(0.0f, 0.0f, 1.0f) * atn::RotMatrix('y', angle));
    atn::Vector3 direction(target - mOwner->GetPosition());
    float squareLength = direction.GetSquareLength();
    float stopLength = 121.0f;
    float walkLength = 196.0f;
    float runLength = 450.0f;
    CharaTask* owner = mOwner;
    if (squareLength <= stopLength) {
        mOwner->SetPushVelocity(-direction.GetNormalize() * 0.2f);
        atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
        mOwner->ControlActionSub(0.0f, rotation, 0.0f, 0);
    } else if (squareLength <= walkLength) {
        owner->SetInertia(player->GetInertia());
        atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
        mOwner->ControlActionSub(0.0f, rotation, 0.0f, 0);
    } else if (squareLength >= runLength) {
        float speed = 1.0f + ((float)sqrt(squareLength) - 14.0f) / 50.0f;
        speed = MIN(speed, 2.0f);
        atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
        mOwner->ControlActionSub(1.0f, rotation, speed, 0);
    } else {
        runLength = sqrt(runLength);
        float rate = (float)sqrt(squareLength) / runLength;
        mOwner->SetInertia(MAX(rate, player->GetInertia()));
        atn::Vector3 rotation(atn::GetRotationFromDirection(direction));
        mOwner->ControlActionSub(0.0f, rotation, 1.0f, 0);
    }
    return 0;
}

ControlChaseCatch::ControlChaseCatch(CharaTask* owner, CharaTask* caughtChara)
    : ControlBase(owner), mCaughtChara(caughtChara) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_HOLD);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_PMN_12A_01, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->SetPosition(owner->GetPosition() + atn::Vector3(0.0f, -0.5f, 0.0f));
}

int ControlChaseCatch::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', mOwner->GetRotation().y));
    atn::Matrix3x4 matrix(atn::ScaleMatrix(mCaughtChara->GetScale()));
    matrix.PreMultiply(atn::EulerMatrix(mOwner->GetRotation()));
    matrix.SetTranslation(mOwner->GetPosition() + direction * 5.0f + atn::Vector3(0.0f, 0.5f, 0.0f));
    if (mCaughtChara->GetAttachMatrix() != 0) {
        // Moves the caught character: whoever owns the matrix that carries it, the matrix is written here.
        *mCaughtChara->GetAttachMatrix() = matrix;
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

boost::function<void()> ControlChaseCatch::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlChaseHold(mOwner, mCaughtChara));
}

int ControlChaseHold::Execute() {
    int result = 0;
    if (mCaughtChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_CHASE_HELD &&
        mCaughtChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_CHASE_CAUGHT) {
        result = 1;
    } else {
        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::RotMatrix('y', mOwner->GetRotation().y));
        atn::Matrix3x4 matrix(atn::ScaleMatrix(mCaughtChara->GetScale()));
        matrix.PreMultiply(atn::EulerMatrix(mOwner->GetRotation()));
        matrix.SetTranslation(mOwner->GetPosition() + direction * 5.0f + atn::Vector3(0.0f, 0.5f, 0.0f));
        if (mCaughtChara->GetAttachMatrix() != 0) {
            // Moves the caught character: whoever owns the matrix that carries it, the matrix is written here.
            *mCaughtChara->GetAttachMatrix() = matrix;
        }
    }
    return result;
}

boost::function<void()> ControlChaseHold::GetNextFunc() const {
    return boost::bind(&CharaTask::SetProgramControl, mOwner,
                       new (MEMORY_TAG_0, "", "", 0) ControlChaseReleased(mOwner, mCaughtChara));
}

int ControlChaseReleased::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

boost::function<void()> ControlChaseReleased::GetNextFunc() const {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_SWAT_TURN);
    return ControlBase::GetNextFunc();
}

}  // namespace chr
