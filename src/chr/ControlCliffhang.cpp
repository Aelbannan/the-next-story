#include "chr/ControlCliffhang.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#include "CharaTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "boost/bind.hpp"

namespace chr {

ControlCliffhang::ControlCliffhang(CharaTask* owner, int pointId, int flags, float angle)
    : ControlBase(owner), mMoving(0), mFinished(0), mStep(STEP_HANGS), mFlags(flags), mDropDown(0),
      mUseOtherMotions(0) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_CLIFFHANG);
    mOwner->ClearChant();
    if (mOwner->GetCrouch() != 0) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetHide() != 0) {
        mOwner->EndHide();
    }
    if ((mFlags & FLAG_OTHER_MOTIONS) == FLAG_OTHER_MOTIONS) {
        mStep = STEP_START;
        mUseOtherMotions = 1;
    }
    StartPoint(pointId, 1, angle);
}

int ControlCliffhang::Execute() {
    if (mFinished == 0) {
        atn::Model* model = mOwner->GetModel();
        atn::Vector3 rot(mOwner->GetRotation());
        switch (mStep) {
            case STEP_START: {
                float rate = 0.0f;  // its constant stands in front of the 2.0f
                if (model->GetMotionFrame(0) <= model->GetMotionEndFrame(0) - 2.0f) {
                    rate = model->GetMotionFrame(0) / (model->GetMotionEndFrame(0) - 2.0f);
                    atn::Vector3 pos(atn::Lerp(mStartPosition, mFromPosition, rate));
                    mOwner->SetPosition(pos);
                    mOwner->SetRotation(atn::Vector3(0.0f, mTurnStep + mOwner->GetRotation().y, 0.0f));
                } else {
                    mOwner->SetPosition(mFromPosition);
                }
                if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                    mStep = STEP_HANGS;
                    StartPoint(mPointId, 0, 0.0f);
                }
                break;
            }
            case STEP_HANGS: {
                if (mMoving == 0) {
                    int motionNo = -1;
                    int dir = GetInputDirection();
                    if (dir >= 0) {
                        motionNo = mMotionNos[dir];
                    }
                    if (motionNo >= 0) {
                        mMoving = 1;
                        model->SetMotion(0, motionNo, 0.0f, 0, 0, 0.1f, 1);
                        if ((mFlags & FLAG_FAST) == FLAG_FAST) {
                            model->SetMotionSpeed(0, 1.5f);
                        }
                        mMoveLength = mMotionLengths[dir];
                    }
                    if (mDropDown != 0) {
                        mFinished = 1;
                    }
                } else {
                    float step = mMoveLength / (mFromPosition - mToPosition).GetLength();
                    float endFrame = model->GetMotionEndFrame(0) - 1.0f;
                    if (endFrame > 0.0f) {
                        float delta = (model->GetMotionSpeed(0) * atn::RenderConfig::instance_->GetFrameStep()) /
                                      endFrame;
                        if (mMoveForward != 0) {
                            mRate += step * delta;
                        } else {
                            mRate -= step * delta;
                        }
                    } else {
                        mRate = 1.0f;
                    }
                    mRate = MIN(MAX(mRate, 0.0f), 1.0f);
                    mOwner->SetPosition(atn::Lerp(mFromPosition, mToPosition, mRate));
                    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                        StartPoint(mNextPointId, 0, 0.0f);
                    } else if (model->GetMotionFrame(0) + model->GetMotionSpeed(0) >= model->GetMotionEndFrame(0)) {
                        int motionNo = -1;
                        float length = 0.0f;
                        if (mRate >= 1.0f) {
                            StartPoint(mNextPointId, 0, 0.0f);
                        } else {
                            if (mAutoMove != 0) {
                                motionNo = mMotionNos[mDirection];
                                length = mMotionLengths[mDirection];
                            } else {
                                int dir = GetInputDirection();
                                if (dir >= 0) {
                                    motionNo = mMotionNos[dir];
                                    length = mMotionLengths[dir];
                                }
                            }
                            if (motionNo >= 0) {
                                model->SetMotion(0, motionNo, 0.0f, 0, 1, 0.1f, 1);
                                mMoveLength = length;
                            } else {
                                mMoving = 0;
                                model->SetMotion(0, mMotionNos[0], 0.0f, 1, 0, 0.1f, 1);
                                model->SetMotionSpeed(0, 1.0f);
                            }
                        }
                    }
                }
                break;
            }
            case STEP_END: {
                if (model->GetMotionFrame(0) <= 30.0f) {
                    float step = atn::RenderConfig::instance_->GetFrameStep();
                    float speed = model->GetMotionSpeed(0);
                    float rate = (speed * step) / model->GetMotionEndFrame(0);
                    atn::Vector3 pos(mOwner->GetPosition());
                    pos += (mOwner->GetDirection() * 4.0f) * rate;
                    mOwner->SetPosition(pos);
                }
                if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                    mFinished = 1;
                }
                break;
            }
        }
    }
    return mFinished != 0;
}

boost::function<void()> ControlCliffhang::GetNextFunc() const {
    if (mDropDown != 0) {
        return boost::bind(&CharaTask::StartDropDown, mOwner, atn::constant::VEC3_ZERO);
    }
    return boost::bind(&CharaTask::EndCliffhang, mOwner);
}

void ControlCliffhang::StartPoint(int pointId, int useAngle, float angle) {
    atn::Model* model = mOwner->GetModel();
    if (!LoadPoint(pointId)) {
        if ((mFlags & FLAG_CLIMB_UP) == FLAG_CLIMB_UP) {
            mStep = STEP_END;
            model->SetMotion(0, mUseOtherMotions != 0 ? MOTION_ID::CH_MWN07 : MOTION_ID::CH_IMN10_04, 0.0f, 0, 0,
                             0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
            mStartPosition = mOwner->GetPosition();
            if (GameVoice::instance_ != 0 && (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_LADDER_END, 0, 1.0f, 10.0f);
            }
        } else {
            mFinished = 1;
        }
        return;
    }

    atn::Vector3 rot(mOwner->GetRotation());
    if (mUsePointRotation != 0) {
        rot.y = mPointRotation.y;
    } else if (useAngle != 0) {
        rot.y = angle;
    }

    switch (mStep) {
        case STEP_START: {
            model->SetMotion(0, mUseOtherMotions != 0 ? MOTION_ID::CH_MWN04 : MOTION_ID::CH_MCN004_02, 0.0f, 0, 1,
                             0.1f, 1);
            mStartPosition = mOwner->GetPosition();
            float diffY = atn::NormalizeAngle(rot.y - mOwner->GetRotation().y);
            mTurnStep = diffY / (model->GetMotionEndFrame(0) - 2.0f);
            if (mUseOtherMotions != 0 && GameVoice::instance_ != 0 &&
                (mOwner->GetType() == CharaTask::TYPE_PLAYER || rand() % 2 == 0)) {
                GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STEP_1, 0, 1.0f, 10.0f);
            }
            break;
        }
        case STEP_HANGS: {
            mOwner->SetPosition(mFromPosition);
            mOwner->SetRotation(rot);
            if (mAutoMove != 0) {
                model->SetMotion(0, mMotionNos[mDirection], 0.0f, 0, 1, 0.1f, 1);
            } else {
                model->SetMotion(0, mMotionNos[0], 0.0f, 1, 0, 0.1f, 1);
            }
            break;
        }
    }

    model->SetActiveSetNum(1);
    model->SetMotionSpeed(0, 1.0f);
    mMoving = mAutoMove;
}

int ControlCliffhang::LoadPoint(int pointId) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return 0;
    }
    const gs::InteractionPointConnect* connect = scene->FindInteractionConnect(gs::InteractionPoint::KIND_CLIFFHANG,
                                                                               pointId);
    if (connect == 0) {
        return 0;
    }

    const gs::InteractionPoint& from = scene->mInteractionPointList[connect->mFrom];
    const gs::InteractionPoint& to = scene->mInteractionPointList[connect->mTo];
    mFromPosition = from.mPosition;
    mToPosition = to.mPosition;
    mPointId = pointId;
    mNextPointId = to.mId;
    mRate = 0.0f;
    mAutoMove = 0;
    mUsePointRotation = 1;

    atn::Vector3 normal;
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    if (to.mPosition.y > from.mPosition.y) {
        if (up.Dot((to.mPosition - from.mPosition).GetNormalize()) > 0.70710677f) {
            mUsePointRotation = 0;
        }
    } else {
        if (up.Dot((from.mPosition - to.mPosition).GetNormalize()) > 0.70710677f) {
            mUsePointRotation = 0;
        }
    }

    if (mUsePointRotation != 0) {
        atn::Vector3 dir(to.mPosition - from.mPosition);
        if (!(fabsf(dir.GetLength()) < FLT_EPSILON)) {
            dir.Normalize();
        }
        atn::Vector3 side = dir.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        if (fabsf(side.GetSquareLength()) < FLT_EPSILON) {
            side = dir.Cross(atn::Vector3(0.0f, 0.0f, -1.0f));
        }
        if (!(fabsf(side.GetSquareLength()) < FLT_EPSILON)) {
            side.Normalize();
        }
        if (atn::ColliList::instance_->FindSegmentHitPosition(0, from.mPosition, from.mPosition + side * 5.0f,
                                                              atn::ColliList::QUERY_NO_CHARA, 0,
                                                 0) != 0) {
            normal = side;
        } else {
            normal = -side;
        }
        if (dir.Cross(normal).y < 0.0f) {
            mDirection = DIRECTION_LEFT;
        } else {
            mDirection = DIRECTION_RIGHT;
        }
    } else {
        if (to.mPosition.y > from.mPosition.y) {
            mDirection = DIRECTION_UP;
        } else {
            mDirection = DIRECTION_DOWN;
        }
    }

    mPointRotation = atn::GetRotationFromDirection(normal);

    switch (from.mCliffhangKind) {
        case 0:
            if (mUseOtherMotions != 0) {
                mMotionNos[0] = MOTION_ID::CH_MWN05;
                mMotionLengths[0] = 0.0f;
                mMotionNos[1] = MOTION_ID::CH_MWN03;
                mMotionLengths[1] = 9.219f;
                mMotionNos[2] = MOTION_ID::CH_MWN02;
                mMotionLengths[2] = 9.219f;
                mMotionNos[3] = MOTION_ID::CH_MCN002;
                mMotionLengths[3] = 5.0f;
                mMotionNos[4] = MOTION_ID::CH_MCN003;
                mMotionLengths[4] = 5.0f;
            } else {
                mMotionNos[0] = MOTION_ID::CH_MCN005;
                mMotionLengths[0] = 0.0f;
                mMotionNos[1] = MOTION_ID::CH_MCN006;
                mMotionLengths[1] = 6.0f;
                mMotionNos[2] = MOTION_ID::CH_MCN006;
                mMotionLengths[2] = 6.0f;
                mMotionNos[3] = MOTION_ID::CH_MCN002;
                mMotionLengths[3] = 5.0f;
                mMotionNos[4] = MOTION_ID::CH_MCN003;
                mMotionLengths[4] = 5.0f;
            }
            break;
        case 1:
            mMotionNos[0] = MOTION_ID::CH_MCN005;
            mMotionLengths[0] = 0.0f;
            mMotionNos[1] = MOTION_ID::CH_IMN10_03;
            mMotionLengths[1] = 12.0f;
            mMotionNos[2] = MOTION_ID::CH_IMN10_03;
            mMotionLengths[2] = 12.0f;
            mMotionNos[3] = MOTION_ID::CH_MCN002;
            mMotionLengths[3] = 5.0f;
            mMotionNos[4] = MOTION_ID::CH_MCN003;
            mMotionLengths[4] = 5.0f;
            break;
        case 2:
            mMotionNos[0] = MOTION_ID::CH_MCN005_01;
            mMotionLengths[0] = 0.0f;
            mMotionNos[1] = MOTION_ID::CH_MCN006;
            mMotionLengths[1] = 6.0f;
            mMotionNos[2] = MOTION_ID::CH_MCN006;
            mMotionLengths[2] = 6.0f;
            mMotionNos[3] = MOTION_ID::CH_MCN002_01;
            mMotionLengths[3] = 5.0f;
            mMotionNos[4] = MOTION_ID::CH_MCN003_01;
            mMotionLengths[4] = 5.0f;
            break;
        case 3:
            mMotionNos[mDirection] = MOTION_ID::CH_IMN10_02;
            mMotionLengths[mDirection] = 10.0f;
            mMoveForward = 1;
            mMoveLength = mMotionLengths[mDirection];
            mAutoMove = 1;
            break;
    }

    return 1;
}

int ControlCliffhang::GetInputDirection() {
    int up = atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP);
    int down = atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN);
    int left = atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT);
    int right = atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT);
    int result = -1;
    if (mDirection == DIRECTION_UP) {
        if (up != 0 && mRate < 1.0f) {
            result = 1;
            mMoveForward = 1;
        } else if (down != 0 && (mFlags & FLAG_DROP_DOWN) == FLAG_DROP_DOWN) {
            mDropDown = 1;
        }
    } else if (mDirection == DIRECTION_DOWN) {
        if (up != 0 && mRate > 0.0f) {
        } else if (down != 0 && mRate < 1.0f) {
            mMoveForward = 1;
            result = 2;
        }
    } else if (mDirection == DIRECTION_LEFT) {
        if (left != 0 && mRate < 1.0f) {
            mMoveForward = 1;
            result = 3;
        } else if (right != 0 && mRate > 0.0f) {
        }
    } else if (mDirection == DIRECTION_RIGHT) {
        if (left != 0 && mRate > 0.0f) {
        } else if (right != 0 && mRate < 1.0f) {
            mMoveForward = 1;
            result = 4;
        }
    }
    return result;
}

atn::Vector3 ControlCliffhang::GetPosition() const {
    CharaTask* owner = mOwner;
    int motionNo = owner->GetModel()->GetMotionNo(0);
    if (motionNo == MOTION_ID::CH_IMN10_04 || motionNo == MOTION_ID::CH_MWN07) {
        return atn::Lerp(mStartPosition, owner->GetPosition(),
                         MIN(1.0f, MAX(0.0f, (owner->GetModel()->GetMotionFrame(0) - 40.0f) / 20.0f)));
    }
    return owner->GetPosition();
}

}  // namespace chr
