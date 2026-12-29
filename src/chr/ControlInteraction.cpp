#include "chr/ControlInteraction.h"

#include <stdlib.h>

#include "BattleTask.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"

namespace chr {

ControlInteractionBase::ControlInteractionBase(CharaTask* owner, int ctrlModeSub, int motionNo) : ControlBase(owner) {
    owner->SetCtrlModeSub(ctrlModeSub);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
}

int ControlInteractionBase::Execute() {
    CharaTask* owner = mOwner;
    atn::Model* model = owner->GetModel();
    if (mBlendTimer > 0) {
        mBlendTimer--;
        float rate = (float)mBlendTimer / 3.0f;
        owner->SetPosition(atn::Lerp(mStartPosition, mPrevPosition, rate));
        mStartPosition += mDirection * mSpeed;
        mPrevPosition += mDirection * mSpeed;
    }
    mOwner->SetPosition(mOwner->GetPosition() + mDirection * mSpeed);
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    return 0;
}

void ControlInteractionBase::Init(const atn::Vector3& start, const atn::Vector3& end, float speed) {
    atn::Vector3 dir = end - start;
    dir.GetLength();  // the result is not used
    dir.Normalize();
    mPrevPosition = mOwner->GetPosition();
    mStartPosition = start;
    mEndPosition = end;
    mDirection = dir;
    mSpeed = speed;
    mBlendTimer = 3;
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    mOwner->StopMove();
}

ControlDuckUnderA::ControlDuckUnderA(CharaTask* owner) : ControlInteractionBase(owner, CharaTask::CTRL_SUB_DUCK_UNDER_A,
                                                                                MOTION_ID::CH_IMA00) {}

int ControlDuckUnderA::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    if (mOwner->CheckFlag(CharaTask::CHARA_FLAG_DUCK_PASS_WALLS)) {
        mOwner->SetFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
    }
    mOwner->MoveWithTurn(1.0f, mOwner->GetRotation(), 1.0f, 1);
    if (mOwner->CheckFlag(CharaTask::CHARA_FLAG_DUCK_PASS_WALLS)) {
        mOwner->ClearFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
    }
    return result;
}

ControlDuckUnderB::ControlDuckUnderB(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_DUCK_UNDER_B, MOTION_ID::CH_IMA01) {
    mDirection = mOwner->GetDirection();
    mSpeed = 0.5f;
    mBlendTimer = 3;
    mPrevPosition = mOwner->GetPosition();
    atn::Segment segment;
    segment.mStart = start;
    segment.mEnd = end;
    atn::GetSquareDistance(mPrevPosition, segment, &mStartPosition);
    mStartPosition += mDirection * -5.0f;
    mOwner->StopMove();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STEP_1, 0, 1.0f, 10.0f);
    }
}

ControlDuckJoist::ControlDuckJoist(CharaTask* owner, const atn::Vector3& rotation)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_DUCK_JOIST, MOTION_ID::CH_IMA01_01) {
    mOwner->SetRotation(rotation);
    mDirection = mOwner->GetDirection();
    mSpeed = 0.5f;
    mBlendTimer = 0;
    mOwner->StopMove();
}

ControlConstrict::ControlConstrict(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end, float speed)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_CONSTRICT, MOTION_ID::CH_IMA03) {
    Init(start, end, speed);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STEP_1, 0, 1.0f, 10.0f);
    }
}

ControlBumpHead::ControlBumpHead(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_BUMP_HEAD, MOTION_ID::CH_IMA05) {
    Init(start, end, 0.52f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_FALL_OVER, 0, 1.0f, 10.0f);
    }
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_AFTER_FALL_OVER, 0x2D, 1.0f, 10.0f);
    }
    if (mOwner->IsPlayer() && GameTask::instance_ != 0) {
        int bumpNum = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_HEAD_BUMP_NUM) + 1 < 999
                      ? GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_HEAD_BUMP_NUM) + 1
                      : 999;
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_HEAD_BUMP_NUM, bumpNum, 0);
    }
}

ControlStepOn::ControlStepOn(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_STEP_ON, MOTION_ID::CH_IMA05_02) {
    Init(start, end, 0.52f);
}

ControlThroughRope::ControlThroughRope(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_THROUGH_ROPE, MOTION_ID::CH_IMA03_01) {
    Init(start, end, 0.467f);
}

// Inlined in ControlDiveIntoWater::ControlDiveIntoWater and Execute; the name is descriptive.
atn::Vector3 ControlDiveIntoWater::GetBodyPos() const {
    const atn::Matrix3x4* mtx = mOwner->GetModel()->GetNodeMatrix("neck");
    if (mtx == 0) {
        mtx = mOwner->GetModel()->GetNodeMatrix("spine1");
    }
    if (mtx == 0) {
        mtx = mOwner->GetModel()->GetNodeMatrix("hips");
    }
    if (mtx == 0) {
        mtx = mOwner->GetModel()->GetNodeMatrix("reference");
    }
    if (mtx != 0) {
        return mtx->GetTranslation();
    }
    return mOwner->GetPosition();
}

ControlDiveIntoWater::ControlDiveIntoWater(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlInteractionBase(owner, CharaTask::CTRL_SUB_DIVE, MOTION_ID::CH_UDN01_02) {
    mDirection = end - start;
    mDirection.y = 0.0f;
    if (!(atn::Abs(mDirection.GetSquareLength()) < FLT_EPSILON)) {
        mDirection.Normalize();
    }
    mOwner->SetRotation(
        atn::Vector3(mOwner->GetRotation().x, atn::GetRotationFromDirection(mDirection).y, mOwner->GetRotation().z));
    mPrevPosition = GetBodyPos();
}

int ControlDiveIntoWater::Execute() {
    int result = 0;
    if (mOwner->GetModel()->GetMotionFrame(0) >= mOwner->GetModel()->GetMotionEndFrame(0)) {
        mOwner->SetPosition(mOwner->GetModel()->GetNodeMatrix(mOwner->GetReferenceNodeNo())->GetTranslation());
        mOwner->GetModel()->SetMotion(0, MOTION_ID::CH_MSN005, 1.0f, 1, 0, 0.1f, 1);
        result = 1;
    }
    atn::Vector3 pos = GetBodyPos();
    if (mOwner->GetModel()->GetMotionFrame(0) < 30.0f && BattleTask::instance_ != 0) {
        BattleTask::instance_->PlaySplash(mPrevPosition, pos, mOwner->GetCollisionRadius());
    }
    mPrevPosition = pos;
    return result;
}

atn::Vector3 ControlDiveIntoWater::GetPosition() const {
    return mOwner->GetModel()->GetNodeMatrix(mOwner->GetReferenceNodeNo())->GetTranslation();
}

}  // namespace chr
