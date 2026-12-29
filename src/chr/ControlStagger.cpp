#include "chr/ControlStagger.h"

#include <macros.h>

#include "GameTask.h"
#include "GameVoice.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "db/CharaParam.h"

namespace chr {

ControlStagger::ControlStagger(CharaTask* owner, int time, int kind)
    : ControlBase(owner), mMoveDirection(0.0f, 0.0f, 0.0f), mMoveSpeed(0.0f) {
    owner->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_STAGGER);
    mTimer = time;
    mOwner->SetGuard(0);
    mOwner->ClearChant();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->IsHidingAtSide()) {
        mOwner->EndHideSide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }

    atn::ColliResult entry;
    int motionNo = MOTION_ID::CH_WTA08;
    int loop = 1;
    atn::Vector3 start;
    atn::Vector3 end;
    start = mOwner->GetPosition();
    start.y += 15.0f;
    end = start;
    end += atn::Vector3(0.0f, 0.0f, 7.5f) * atn::RotMatrixY(mOwner->GetRotation().y - (float)M_PI / 2.0f);

    if (db::GetPlayerTypeFromCharaId(mOwner->GetCharaId()) == db::PLAYER_TYPE_QUARK) {
        kind = KIND_LOOP;
    }

    if (kind == KIND_NORMAL) {
        float x = mOwner->mMotionSpeeds.x;
        float y = mOwner->mMotionSpeeds.y;
        float z = mOwner->mMotionSpeeds.z;
        float inertia = mOwner->mInertia;
        if (inertia > z) {
            motionNo = MOTION_ID::CH_AMA08;
            loop = 0;
        } else if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                 0) != 0) {
            motionNo = MOTION_ID::CH_IMA08;
            loop = 0;
            mMoveDirection = atn::Vector3(0.0f, 0.0f, 1.0f) * atn::RotMatrixY(mOwner->GetRotation().y);
            mMoveSpeed = 7.5f / 38.0f;
        } else if (inertia > y) {
            motionNo = MOTION_ID::CH_ASA08;
            loop = 0;
        } else if (inertia > x) {
            motionNo = MOTION_ID::CH_IMA11;
            loop = 1;
        }
    }
    if (kind == KIND_LOOP) {
        motionNo = MOTION_ID::CH_WTA08;
        loop = 1;
    } else if (kind == KIND_FALL_OVER) {
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) != 0) {
            motionNo = MOTION_ID::CH_IMA08;
            loop = 0;
            mMoveDirection = atn::Vector3(0.0f, 0.0f, 1.0f) * atn::RotMatrixY(mOwner->GetRotation().y);
            mMoveSpeed = 7.5f / 38.0f;
        } else {
            motionNo = MOTION_ID::CH_ASA08;
            loop = 0;
        }
    } else if (kind == KIND_EARTHQUAKE) {
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) != 0) {
            motionNo = MOTION_ID::CH_IMA08;
            loop = 0;
            mMoveDirection = atn::Vector3(0.0f, 0.0f, 1.0f) * atn::RotMatrixY(mOwner->GetRotation().y);
            mMoveSpeed = 7.5f / 38.0f;
        } else {
            motionNo = MOTION_ID::CH_AMA08;
            loop = 0;
        }
    }

    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0) {
        if (kind == KIND_FALL_OVER) {
            GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_FALL_OVER, 0, 1.0f, 10.0f);
        } else if (kind == KIND_EARTHQUAKE) {
            GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_EARTHQUAKE_FALL, 0, 1.0f, 10.0f);
        }
    }
}

int ControlStagger::Execute() {
    float move = 0.0f;
    float speed = 1.0f;
    atn::Vector3 rotation(mOwner->GetRotation());
    mTimer--;
    int motionNo = mOwner->GetModel()->GetMotionNo(0);
    bool loop = mOwner->GetModel()->IsMotionLoop(0);
    if (!loop) {
        if (motionNo == MOTION_ID::CH_IMA08) {
            atn::Vector3 pos(mOwner->GetPosition());
            pos += mMoveDirection * mMoveSpeed;
            mOwner->SetPosition(pos);
        }
        atn::Model* model = mOwner->GetModel();
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            return 1;
        }
    } else if (mTimer <= 0) {
        return 1;
    }
    mOwner->ControlActionSub(move, rotation, speed, 0);
    return 0;
}

ControlSlip::ControlSlip(CharaTask* owner, int inPlace) : ControlBase(owner), mInPlace(inPlace) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_SLIP);
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    mOwner->ClearChant();
    mOwner->SetGuard(0);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_PMN_10_03, 0.0f, 0, 1, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mDirection = mOwner->GetDirection();
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_FALL_OVER, 0, 1.0f, 10.0f);
    }
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_AFTER_FALL_OVER, 0x2D, 1.0f, 10.0f);
    }
    if (mOwner->IsPlayer() && GameTask::instance_ != 0) {
        GameTask::instance_->SetGlobalFlag(
            GLOBAL_FLAG_FALL_OVER_NUM, MIN(GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_FALL_OVER_NUM) + 1, 999), 0);
    }
    if (mInPlace != 0) {
        mOwner->SetTwist(0.0f, 0.0f);
        mOwner->ClearUpperRandomMotion();
        mOwner->SetInertia(0.0f);
        mOwner->SetVelocity(atn::constant::VEC3_ZERO);
    }
}

int ControlSlip::Execute() {
    atn::Model* model = mOwner->GetModel();
    float move = 0.0f;
    float speed = 0.0f;
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    if (mInPlace == 0) {
        move = 1.0f;
        float frame = model->GetMotionFrame(0);
        if (frame <= 20.0f) {
            speed = 0.8f;
        } else if (frame <= 30.0f) {
            speed = 0.5f;
        } else if (frame <= 40.0f) {
            speed = 0.3f;
        } else {
            speed = 0.1f;
        }
    }
    if (mInPlace == 0 || !mOwner->IsNpc()) {
        mOwner->ControlActionSub(move, atn::GetRotationFromDirection(mDirection), speed, 0);
    }
    return 0;
}

}  // namespace chr
