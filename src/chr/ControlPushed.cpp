#include "chr/ControlPushed.h"

#include <macros.h>

#include <boost/bind.hpp>
#include <cstring>

#include "ChaserNpc.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/SoundHandle.h"
#include "chr/ControlChase.h"
#include "chr/ControlExtern.h"
#include "db/CharaParam.h"

namespace chr {

static const char* const sSeNames[] = {"SE_BTCOM_041"};

// 0x801C4738
atn::SoundHandle PlayPushedSe(int no, const atn::Vector3& position, float volume) {
    return atn::SE::Play(sSeNames[no], position, volume, 0, -1);
}

// 0x801C4750: does the character get angry; the player characters and some models do not.
int CanGetAngry(const CharaTask* chara) {
    if (db::GetPlayerTypeFromCharaId(chara->GetCharaId()) >= 0) {
        return 0;
    }
    if (chara->GetCharaId() >= db::CHARA_ID_KANAN_WEDDING_DRESS &&
        chara->mCharaId <= db::CHARA_ID_KANAN_WEDDING_DRESS_MINI) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np201") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "pc007") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np205") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np204") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np211") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np203") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np206") != 0) {
        return 0;
    }
    if (strstr(chara->GetModel()->GetName(), "np213") != 0) {
        return 0;
    }
    return 1;
}

ControlPushedDown::ControlPushedDown(CharaTask* owner, const atn::Vector3& direction, int endFallEarly, int heavy,
                                     int playVoice)
    : ControlBase(owner), mReturnToStart(heavy), mEndFallEarly(endFallEarly), mPlayVoice(playVoice) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_PUSHED_DOWN);
    mOwner->SetCrouch(0);
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    mOwner->ClearUpperRandomMotion();
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    atn::Vector3 front = mOwner->GetDirection();
    float dot = front.Dot(direction);
    if (dot > 0.70710677f) {
        model->SetMotion(0, MOTION_ID::CH_PSN_03B, 0.0f, 0, 1, 0.1f, 1);
        model->SetMotionFrame(0, 5.0f);
        model->SetMotionSpeed(0, 1.1f);
    } else if (dot < -0.70710677f) {
        model->SetMotion(0, MOTION_ID::CH_PSN_03F, 0.0f, 0, 1, 0.1f, 1);
        model->SetMotionFrame(0, 5.0f);
        model->SetMotionSpeed(0, 1.1f);
    } else {
        float angle = atn::GetRotationFromDirection(direction).y;
        if (atn::NormalizeAngle(angle - mOwner->GetRotation().y) < 0.0f) {
            model->SetMotion(0, MOTION_ID::CH_PSN_03L, 0.0f, 0, 1, 0.1f, 1);
            model->SetMotionFrame(0, 8.0f);
            model->SetMotionSpeed(0, 1.1f);
        } else {
            model->SetMotion(0, MOTION_ID::CH_PSN_03R, 0.0f, 0, 1, 0.1f, 1);
            model->SetMotionFrame(0, 5.0f);
            model->SetMotionSpeed(0, 1.1f);
        }
    }
    atn::Vector3 velocity = direction * 1.6f;
    velocity.y *= 0.3f;
    mOwner->SetPushVelocity(velocity);
    mRotation = mOwner->GetRotation();
    mStartPosition = mOwner->GetPosition();
    mStartRotation = mOwner->GetRotation();
    mStep = STEP_FALLS;
    atn::SoundHandle handle = PlayPushedSe(0, mOwner->GetPosition(), 0.5f);
    handle.SetPitch(0.2f * RANDOM_RATE() + 1.0f - 0.1f, 0);
    if (mPlayVoice != 0 && GameVoice::instance_ != 0 && rand() % 3 > 0) {
        if (ChaserNpc::GetInstance() == 0 || ChaserNpc::GetInstance()->GetState() == ChaserNpc::STATE_NONE ||
            ChaserNpc::GetInstance()->GetState() == ChaserNpc::STATE_STOP) {
            CharaTask* speaker = GameVoice::instance_->GetSpeaker();
            if (speaker == 0 || (speaker != mOwner && speaker->mVoiceTable != mOwner->mVoiceTable)) {
                int level = GameTask::instance_ != 0 ? GameTask::instance_->GetFavorabilityLevel() : 0;
                if (level == 1) {
                    GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_PUSHED_LOW, 10.0f);
                } else if (level == 2) {
                    GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_PUSHED_MIDDLE, 10.0f);
                } else if (level >= 3) {
                    GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_PUSHED_HIGH, 10.0f);
                } else {
                    GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_PUSHED, 10.0f);
                }
            }
        }
    }
    if (mOwner->IsNpc() && GameTask::instance_ != 0) {
        int count = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_PUSHED_NUM);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_PUSHED_NUM, MIN(count + 1, 999), 0);
    }
}

int ControlPushedDown::Execute() {
    float move = 0.0f;
    float speed = 1.0f;
    atn::Model& model = *mOwner->GetModel();
    int result = 0;
    atn::Vector3 rotation(mRotation);
    switch (mStep) {
    case STEP_FALLS:
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0) ||
            (mEndFallEarly != 0 && model.GetMotionFrame(0) >= 30.0f)) {
            int level = GameTask::instance_ != 0 ? GameTask::instance_->GetFavorabilityLevel() : 0;
            if (!CanGetAngry(mOwner)) {
                level = 0;
            }
            if (PlayerManager::instance_ != 0) {
                PlayerTask* player = PlayerManager::instance_->GetLeader();
                if (player != 0 && (player->GetPosition() - mOwner->GetPosition()).GetSquareLength() >= 10000.0f) {
                    level = 0;
                }
            }
            if (mPlayVoice != 0 && GameVoice::instance_ != 0) {
                if (GameVoice::instance_->GetSpeaker() == mOwner) {
                    if (level == 1) {
                        GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_AFTER_PUSHED_LOW, 10.0f);
                    } else if (level == 2) {
                        GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_AFTER_PUSHED_MIDDLE,
                                                               10.0f);
                    } else if (level >= 3) {
                        GameVoice::instance_->OpenVoiceMessage(mOwner, db::VoiceTable::MESSAGE_AFTER_PUSHED_HIGH,
                                                               10.0f);
                    }
                }
            }
            if (level > 1) {
                mStep = STEP_TURNS;
            } else if (mReturnToStart == 0) {
                result = 1;
            } else {
                mStep = STEP_GOES_BACK;
            }
        } else {
            mOwner->ControlActionSub(move, rotation, speed, 0);
            mOwner->ClearTwist();
        }
        break;
    case STEP_TURNS: {
        model.SetMotion(0, MOTION_ID::CH_WKN00, move, 1, 0, 0.1f, 1);
        model.SetActiveSetNum(1);
        model.SetMotionSpeed(0, 1.5f);
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetLeader() : 0;
        if (player != 0) {
            atn::Vector3 direction = player->GetPosition() - mOwner->GetPosition();
            if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                direction.Normalize();
            }
            atn::DirectionToRotation(direction);
            float angle = atn::NormalizeAngle(direction.y - mOwner->GetRotation().y);
            float limit = atn::math::DegreeToRadian(10.0f);
            if (angle > limit) {
                angle = limit;
            } else if (angle < -limit) {
                angle = -limit;
            }
            atn::Vector3 newRotation(mOwner->GetRotation());
            newRotation.y += angle;
            mOwner->SetRotation(newRotation);
            if (fabsf(angle) < limit) {
                mRotation = mOwner->GetRotation();
                mStep = STEP_ANGRY;
                model.SetActiveSetNum(1);
                model.SetMotionWeight(0, 1.0f);
                model.SetMotionSpeed(0, 1.0f);
                model.SetMotion(0, MOTION_ID::CH_PMN_03_04, 0.0f, 0, 1, 0.1f, 1);
            }
        } else {
            mStep = STEP_GOES_BACK;
        }
        break;
    }
    case STEP_ANGRY:
        if (model.GetMotionFrame(0) >= model.GetMotionEndFrame(0)) {
            if (mReturnToStart == 0) {
                result = 1;
            } else {
                mStep = STEP_GOES_BACK;
            }
        }
        mOwner->ControlActionSub(move, rotation, speed, 0);
        mOwner->ClearTwist();
        break;
    case STEP_GOES_BACK: {
        model.SetMotion(0, MOTION_ID::CH_WKN00, move, 1, 0, 0.1f, 1);
        model.SetActiveSetNum(1);
        model.SetMotionSpeed(0, 1.2f);
        atn::Vector3 position(mOwner->GetPosition());
        atn::Vector3 direction = mStartPosition - position;
        float distance = direction.GetLength();
        if (distance < 0.01f) {
            atn::Vector3 newRotation(mOwner->GetRotation());
            float angle = atn::NormalizeAngle(mStartRotation.y - newRotation.y);
            if (angle > atn::math::DegreeToRadian(10.0f)) {
                angle = atn::math::DegreeToRadian(10.0f);
            } else if (angle < atn::math::DegreeToRadian(-10.0f)) {
                angle = atn::math::DegreeToRadian(-10.0f);
            }
            newRotation.y += angle;
            mOwner->SetRotation(newRotation);
            if (atn::Abs(angle) < atn::math::DegreeToRadian(10.0f)) {
                result = 1;
            }
        } else {
            if (distance > 0.3f) {
                direction.Normalize();
                position += direction * 0.3f;
            } else {
                position = mStartPosition;
            }
            mOwner->SetPosition(position);
            atn::Vector3 newRotation(mOwner->GetRotation());
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - newRotation.y);
            if (angle > atn::math::DegreeToRadian(10.0f)) {
                angle = atn::math::DegreeToRadian(10.0f);
            } else if (angle < atn::math::DegreeToRadian(-10.0f)) {
                angle = atn::math::DegreeToRadian(-10.0f);
            }
            newRotation.y += angle;
            mOwner->SetRotation(newRotation);
        }
        break;
    }
    }
    return result;
}

int ControlPushedDown::CanPushAgain() const {
    int result = 0;
    if (mReturnToStart == 0 && mOwner->GetModel()->GetMotionFrame(0) > 20.0f) {
        result = 1;
    }
    return result;
}

ControlOttotto::ControlOttotto(CharaTask* owner, const atn::Vector3& direction, int time, int motionNo)
    : ControlBase(owner), mDirection(direction), mTimer(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_OTTOTTO);
    mOwner->SetCrouch(0);
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    mOwner->ClearUpperRandomMotion();
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    if (motionNo != -1) {
        model->SetMotion(0, motionNo, 0.0f, 0, 1, 0.1f, 1);
    } else if (mOwner->GetDirection().Dot(mDirection) > 0.0f) {
        model->SetMotion(0, MOTION_ID::CH_IMA08_01, 0.0f, 0, 1, 0.1f, 1);
    } else {
        model->SetMotion(0, MOTION_ID::CH_IMA08_02, 0.0f, 0, 1, 0.1f, 1);
        mDirection = -mDirection;
    }
    mOwner->SetInertia(0.0f);
    mOwner->mVelocity = atn::Vector3(0.0f, 0.0f, 0.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_OTTOTTO_1, 0, 1.0f, 10.0f);
    }
}

int ControlOttotto::Execute() {
    mTimer--;
    atn::Model* model = mOwner->GetModel();
    if (mOwner->IsPlayer()) {
        if (mTimer <= 0) {
            atn::Vector3 stick = mOwner->GetStickRotation();
            atn::Vector3 direction = model->GetMotionNo(0) == MOTION_ID::CH_IMA08_01 ? -mDirection : mDirection;
            float angle = atn::NormalizeAngle(stick.y - atn::GetRotationFromDirection(direction).y);
            if (mOwner->GetStickLength() > 0.4f && angle < (float)M_PI / 2.0f) {
                return 1;
            }
        }
    } else if (mTimer <= 0) {
        return 1;
    }
    if (model->GetMotionNo(0) == MOTION_ID::CH_IMA08_01 && model->GetMotionFrame(0) < 10.0f) {
        mOwner->SetPosition(mOwner->GetPosition() - mDirection.GetNormalize() * 0.3f);
    }
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        return 1;
    }
    mOwner->ControlActionSub(0.0f, atn::GetRotationFromDirection(mDirection), 1.0f, 0);
    mOwner->ClearTwist();
    return 0;
}

ControlPushedAvoid::ControlPushedAvoid(CharaTask* owner, const atn::Vector3& direction, CharaTask* chara)
    : ControlBase(owner), mTime(0.0f), mPassingChara(chara) {
    mWasFollowing = owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHASE_FOLLOW;
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_PUSHED_AVOID);
    mOwner->SetCrouch(0);
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    mOwner->ClearUpperRandomMotion();
    atn::Model* model = mOwner->GetModel();
    model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_WALK), 0.0f, 0, 0, 0.1f, 1);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, -2.0f);
    model->SetMotionFrame(0, model->GetMotionEndFrame(0));
    atn::Vector3 side = chara->GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    if (side.Dot(direction) > 0.0f) {
        mDirection = (direction + side).GetNormalize();
    } else {
        mDirection = (direction - side).GetNormalize();
    }
    mStartPosition = mOwner->GetPosition();
    mStartRotation = mOwner->GetRotation();
    mOwner->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mStep = STEP_STEPS_ASIDE;
}

int ControlPushedAvoid::Execute() {
    int result = 0;
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTime = mTime + step;
    atn::Model* model = mOwner->GetModel();
    switch (mStep) {
    case STEP_STEPS_ASIDE:
        if (mTime >= 0.6f * (model->GetMotionEndFrame(0) / fabsf(model->GetMotionSpeed(0)))) {
            model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_WAIT), 0.0f, 1, 0, 0.1f, 1);
            model->SetActiveSetNum(1);
            model->SetMotionSpeed(0, 1.0f);
            mStep = STEP_WAITS;
        } else {
            mOwner->ClearTwist();
            float rate = MIN(1.0f, mTime / 8.0f);
            float speed = atn::Lerp(1.5f, 0.5f, rate);
            atn::Vector3 position = mOwner->GetPosition() + mDirection * speed;
            mOwner->SetPosition(position);
            atn::Vector3 rotation(mOwner->GetRotation());
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(-mDirection).y - rotation.y);
            if (angle > atn::math::DegreeToRadian(10.0f)) {
                angle = atn::math::DegreeToRadian(10.0f);
            } else if (angle < atn::math::DegreeToRadian(-10.0f)) {
                angle = atn::math::DegreeToRadian(-10.0f);
            }
            rotation.y += angle;
            mOwner->SetRotation(rotation);
            break;
        }
    case STEP_WAITS: {
        atn::Vector3 direction = mStartPosition - mPassingChara->GetPosition();
        if (direction.GetLength() > 5.0f) {
            atn::Segment segment;
            segment.mStart = mOwner->GetPosition();
            segment.mEnd = mStartPosition;
            segment.mStart.y += 5.0f;
            segment.mEnd.y += 5.0f;
            if (!atn::HitSegmentCapsule(0, segment, mPassingChara->GetColliCapsule()->GetShape())) {
                model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_WALK), 0.0f, 1, 0, 0.1f, 1);
                model->SetActiveSetNum(1);
                model->SetMotionSpeed(0, 2.0f);
                mStep = STEP_GOES_BACK;
            }
        }
        break;
    }
    case STEP_GOES_BACK: {
        atn::Vector3 position(mOwner->GetPosition());
        atn::Vector3 direction = mStartPosition - position;
        float distance = direction.GetLength();
        if (distance < 0.01f) {
            result = 1;
            mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            if (distance > 0.8f) {
                direction.Normalize();
                position += direction * 0.8f;
            } else {
                position = mStartPosition;
            }
            mOwner->SetPosition(position);
            atn::Vector3 rotation(mOwner->GetRotation());
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - rotation.y);
            if (angle > atn::math::DegreeToRadian(10.0f)) {
                angle = atn::math::DegreeToRadian(10.0f);
            } else if (angle < atn::math::DegreeToRadian(-10.0f)) {
                angle = atn::math::DegreeToRadian(-10.0f);
            }
            rotation.y += angle;
            mOwner->SetRotation(rotation);
        }
        break;
    }
    }
    return result;
}

void ControlPushedAvoid::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

boost::function<void()> ControlPushedAvoid::GetNextFunc() const {
    if (mWasFollowing != 0) {
        return boost::bind(&CharaTask::SetProgramControl, mOwner,
                           new (MEMORY_TAG_0, "", "", 0) ControlChaseFollow(mOwner));
    }
    return ControlBase::GetNextFunc();
}

}  // namespace chr
