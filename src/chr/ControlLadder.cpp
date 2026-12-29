#include "chr/ControlLadder.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#include "CharaTask.h"
#include "GameVoice.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/Sphere.h"

namespace chr {

ControlLadder::ControlLadder(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlBase(owner), mStartPosition(start), mGoalPosition(end), mLeanOffset(0.0f) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_LADDER);
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, mStartPosition.y < mGoalPosition.y ? MOTION_ID::CH_IMN10_01 : MOTION_ID::CH_IMN10_00, 0.0f, 0,
                     0, 0.1f, 1);
    atn::Vector3 direction(mGoalPosition - mStartPosition);
    float length = direction.GetLength();
    direction.Normalize();
    mDirection = direction;
    mStep = STEP_START;
    direction.y = 0.0f;
    direction.Normalize();
    mOwner->SetPosition(mStartPosition);
    mOwner->SetRotation(atn::GetRotationFromDirection(direction));
    mOwner->StopMove();
    mOwner->SetMotionMoveFlags(1, 0, 0);
    mIsUp = mDirection.y > 0.0f;
}

int ControlLadder::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    switch (mStep) {
        case STEP_START:
            if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 1.0f) {
                if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_00) {
                    atn::Vector3 rotation(mOwner->GetRotation());
                    rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
                    mOwner->SetRotation(rotation);
                }
                model->SetMotion(0, MOTION_ID::CH_IMN10_03, 1.0f, 1, 0, 0.1f, 1);
                mOwner->SetMotionMoveFlags(0, 0, 0);
                mStep = STEP_CLIMBS;
            } else {
                atn::Vector3 position(mOwner->GetPosition());
                if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_01) {
                    atn::Vector3 goal(mGoalPosition);
                    if (goal.y - position.y < 1.0f) {
                        mStep = STEP_END;
                        model->SetMotion(0, MOTION_ID::CH_IMN10_04, 0.0f, 0, 0, 0.1f, 1);
                        model->SetMotionSpeed(0, 1.0f);
                        model->SetMotionFrame(0, 24.0f);
                        mMotionStartPosition = position;
                        mMotionStartPosition.y -= 16.0f;
                        position = goal;
                        mOwner->SetMotionMoveFlags(0, 0, 0);
                        if (GameVoice::instance_ != 0 &&
                            (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                            GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_LADDER_END, 0, 1.0f,
                                                                  10.0f);
                        }
                    }
                } else {
                    atn::Vector3 goal(mGoalPosition);
                    if (goal.y - position.y > -18.0f) {
                        mStep = STEP_END;
                        model->SetMotion(0, MOTION_ID::CH_IMN10_05, 1.0f, 0, 0, 0.1f, 1);
                        model->SetMotionSpeed(0, 1.0f);
                        mMotionStartPosition = position;
                        mMotionGoalPosition = goal;
                        atn::Vector3 rotation(mOwner->GetRotation());
                        rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
                        mOwner->SetRotation(rotation);
                        mOwner->SetMotionMoveFlags(0, 0, 0);
                        if (GameVoice::instance_ != 0 &&
                            (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                            GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_LADDER_END, 0, 1.0f,
                                                                  10.0f);
                        }
                    }
                }
                mOwner->SetPosition(position);
            }
            break;
        case STEP_CLIMBS: {
            bool isUp = mDirection.y > 0.0f;
            float move = 0.0f;
            if (mOwner->GetType() == CharaTask::TYPE_PLAYER && !mOwner->mAutoClimb) {
                float stick = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
                if (fabsf(stick) > 0.4f) {
                    if (stick > 0.0f) {
                        move = 0.3f;
                    } else {
                        move = -0.3f;
                    }
                    move *= (fabsf(stick) - 0.4f) / 0.6f;
                    mIsUp = stick > 0.0f;
                }
            } else {
                move = isUp ? 0.3f : -0.3f;
                mIsUp = isUp;
            }
            model->SetMotionSpeed(0, move / 0.3f);
            atn::Vector3 position(mOwner->GetPosition());
            atn::Vector3 rotation(mOwner->GetRotation());
            int isClimbing = 1;
            position += mDirection * (isUp ? move : -move);
            if (move > 0.0f) {
                atn::Vector3 goal(isUp ? mGoalPosition : mStartPosition);
                if (goal.y - position.y < 1.0f) {
                    mStep = STEP_END;
                    model->SetMotion(0, MOTION_ID::CH_IMN10_04, 0.0f, 0, 0, 0.1f, 1);
                    model->SetMotionSpeed(0, 1.0f);
                    model->SetMotionFrame(0, 24.0f);
                    mMotionStartPosition = position;
                    mMotionStartPosition.y -= 16.0f;
                    position = goal;
                    isClimbing = 0;
                    if (GameVoice::instance_ != 0 && (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_LADDER_END, 0, 1.0f, 10.0f);
                    }
                }
            } else if (move < 0.0f) {
                atn::Vector3 goal(!isUp ? mGoalPosition : mStartPosition);
                if (goal.y - position.y > -18.0f) {
                    mStep = STEP_END;
                    model->SetMotion(0, MOTION_ID::CH_IMN10_05, 0.0f, 0, 0, 0.1f, 1);
                    model->SetMotionSpeed(0, 1.0f);
                    mMotionStartPosition = position;
                    mMotionGoalPosition = goal;
                    isClimbing = 0;
                    if (GameVoice::instance_ != 0 && (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_LADDER_END, 0, 1.0f, 10.0f);
                    }
                }
            }
            atn::ColliResult entry;
            if (isClimbing) {
                atn::Vector3 start(position - mOwner->GetDirection() * 8.0f);
                atn::Vector3 end(position + mOwner->GetDirection() * 8.0f);
                start.y -= 5.0f;
                end.y -= 5.0f;
                if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0) != 0) {
                    position.x = entry.mContact.x;
                    position.z = entry.mContact.z;
                    rotation = atn::GetRotationFromDirection(-entry.mNormal);
                }
            }
            mOwner->SetPosition(position);
            mOwner->SetRotation(rotation);
            int isHit = 0;
            atn::Sphere sphere;
            atn::Sphere other;
            sphere.mCenter = model->GetNodeMatrix("spine") != 0 ? atn::GetTranslation(*model->GetNodeMatrix("spine"))
                                                                : position;
            sphere.mRadius = 9.0f;
            other.mRadius = 9.0f;
            for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
                if (player == mOwner) {
                    continue;
                }
                if (player->IsLiving() && player->IsQueriedTask() &&
                    player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    player->GetCtrlModeSub() == CharaTask::CTRL_SUB_LADDER) {
                    other.mCenter = player->GetModel()->GetNodeMatrix("spine") != 0
                                        ? atn::GetTranslation(*player->GetModel()->GetNodeMatrix("spine"))
                                        : player->GetPosition();
                    if (atn::IsOverlap(sphere, other)) {
                        isHit = 1;
                        break;
                    }
                }
            }
            if (isHit) {
                mLeanOffset = MIN(0.5f + mLeanOffset, 3.0f);
            } else {
                mLeanOffset = MAX(mLeanOffset - 0.5f, 0.0f);
            }
            break;
        }
        case STEP_END:
            if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_05) {
                float rate = MIN(1.0f, 1.1f * (model->GetMotionFrame(0) / model->GetMotionEndFrame(0)));
                atn::Vector3 position(atn::Lerp(mMotionStartPosition, mMotionGoalPosition, rate));
                mOwner->SetPosition(position);
            }
            if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                mOwner->SetMotionMoveFlags(0, 0, 0);
                result = 1;
            }
            break;
    }
    return result;
}

atn::Vector3 ControlLadder::GetPosition() const {
    atn::Model* model = mOwner->GetModel();
    if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_04) {
        float end = model->GetMotionEndFrame(0) - 24.0f;
        float frame = model->GetMotionFrame(0) - 24.0f;
        return atn::Lerp(mMotionStartPosition, mOwner->GetPosition(), MIN(1.0f, MAX(0.0f, frame / end)));
    } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_01) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y -= 16.0f;
        return atn::Lerp(mOwner->GetPosition(), position,
                         MIN(1.0f, MAX(0.0f, model->GetMotionFrame(0) / model->GetMotionEndFrame(0))));
    } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_00) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y -= 16.0f;
        return atn::Lerp(mOwner->GetPosition(), position,
                         MIN(1.0f, MAX(0.0f, model->GetMotionFrame(0) / model->GetMotionEndFrame(0))));
    } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_03) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y -= 16.0f;
        return position;
    } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMN10_05) {
        atn::Vector3 position(mOwner->GetPosition());
        position.y -= 16.0f * MAX(0.0f, 1.0f - (1.0f + model->GetMotionFrame(0)) / model->GetMotionEndFrame(0));
        return position;
    }
    return mOwner->GetPosition();
}

void ControlLadder::UpdateMotionCallback() {
    if (mStep == STEP_CLIMBS) {
        atn::Model* model = mOwner->GetModel();
        atn::MotionBuffer* buffers = &model->mMotionBuffers[0];
        atn::MotionBuffer& hips = buffers[model->GetNodeNoByName("hips", 0)];
        hips.mTranslation.x += mOwner->GetType() == CharaTask::TYPE_PLAYER ? mLeanOffset : -mLeanOffset;
    }
}

ControlAlleyWay::ControlAlleyWay(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlBase(owner), mStartPosition(start), mGoalPosition(end) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_ALLEY_WAY);
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IMA02L, 0.0f, 1, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mOwner->SetPosition(start);
    atn::Vector3 direction(end - start);
    float length = direction.GetLength();
    direction.Normalize();
    mDirection = direction;
    mMoveTime = 3.0f + length / 0.3f;
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    mOwner->StopMove();
}

int ControlAlleyWay::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetType() == CharaTask::TYPE_PLAYER && !mOwner->mAutoClimb) {
        atn::Vector3 rotation = mOwner->GetStickRotation();
        float move;
        if (model->GetMotionNo(0) == MOTION_ID::CH_IMA02W ||
            model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 1.0f) {
            move = 0.3f;
            if (fabsf(atn::NormalizeAngle(rotation.y - mOwner->GetRotation().y)) > (float)M_PI / 2.0f) {
                move = -move;
            }
            if (mOwner->GetStickLength() < 0.4f) {
                move = 0.0f;
            }
            if (fabsf(move) < FLT_EPSILON) {
                model->SetMotion(0, MOTION_ID::CH_IMA02W, 0.0f, 1, 0, 0.1f, 1);
            } else if (move > 0.0f) {
                model->SetMotion(0, MOTION_ID::CH_IMA02L, 0.0f, 1, 0, 0.1f, 1);
            } else {
                model->SetMotion(0, MOTION_ID::CH_IMA02R, 0.0f, 1, 0, 0.1f, 1);
            }
        } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMA02L) {
            move = 0.3f;
        } else if (model->GetMotionNo(0) == MOTION_ID::CH_IMA02R) {
            move = -0.3f;
        } else {
            move = 0.0f;
        }
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * move;
        atn::Vector3 way(mGoalPosition - position);
        if (way.GetSquareLength() < 1.0f && model->GetMotionNo(0) == MOTION_ID::CH_IMA02L) {
            result = 1;
        }
        way = mStartPosition - position;
        if (way.GetSquareLength() < 1.0f && model->GetMotionNo(0) == MOTION_ID::CH_IMA02R) {
            result = 1;
        }
        mOwner->SetPosition(position);
    } else {
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * 0.3f;
        atn::Vector3 way(mGoalPosition - position);
        if (way.GetSquareLength() < 1.0f) {
            result = 1;
        }
        mOwner->SetPosition(position);
    }
    return result;
}

ControlClimbDeck::ControlClimbDeck(CharaTask* owner, const atn::Vector3& rotation) : ControlBase(owner), mFrame(0) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CLIMB_DECK);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IMN10_04, 1.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotionFrame(0, 30.0f);
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrixY(rotation.y));
    atn::Vector3 start(mOwner->GetPosition());
    atn::Vector3 end(start);
    start.y += 40.0f;
    start += direction * 15.0f;
    end += direction * 15.0f;
    atn::ColliResult entry;
    mGoalPosition = mOwner->GetPosition() + direction * 10.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
        start = mOwner->GetPosition();
        start.y = entry.mContact.y - 2.0f;
        end = start;
        end += direction * 15.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) != 0) {
            mGoalPosition = entry.mContact;
            mGoalPosition.y += 2.0f;
            mGoalPosition += direction * 4.0f;
        }
    }
    mOwner->SetPosition(mGoalPosition);
    mOwner->SetRotation(rotation);
}

int ControlClimbDeck::Execute() {
    mFrame++;
    float frame = mOwner->mModel.GetMotionFrame(0);
    int result = 0;
    if (frame >= mOwner->mModel.GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

ControlCrawling::ControlCrawling(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end)
    : ControlBase(owner), mStartPosition(start), mGoalPosition(end), mStep(STEP_START) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CRAWLING);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_IMA15_00, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.25f);
    mOwner->SetPosition(start);
    atn::Vector3 direction(end - start);
    float length = direction.GetLength();
    direction.Normalize();
    mDirection = direction;
    mMoveTime = 3.0f + length / 0.6f;
    mOwner->SetRotation(atn::GetRotationFromDirection(mDirection));
    mOwner->StopMove();
}

int ControlCrawling::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if (mStep == STEP_START) {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            model->SetMotion(0, MOTION_ID::CH_IMA15_01, 0.0f, 1, 0, 0.1f, 1);
            mStep = STEP_CRAWLS;
        }
    } else if (mStep == STEP_CRAWLS) {
        atn::Vector3 position(mOwner->GetPosition());
        float speed = 0.6f;
        float length = (mGoalPosition - position).GetLength();
        if (length < speed) {
            speed = length;
        }
        position += mDirection * speed;
        atn::Vector3 way(mGoalPosition - position);
        if (way.GetSquareLength() < 1.0f) {
            model->SetMotion(0, MOTION_ID::CH_IMA15_02, 0.0f, 0, 0, 0.1f, 1);
            mStep = STEP_END;
        } else {
            mOwner->SetPosition(position);
        }
    } else if (mStep == STEP_END) {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            result = 1;
        }
    }
    return result;
}

}  // namespace chr
