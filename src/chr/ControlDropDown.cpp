#include "chr/ControlDropDown.h"

#include "BattleTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MP/Manager2.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

namespace chr {

ControlDropDown::ControlDropDown(CharaTask* owner, const atn::Vector3& velocity)
    : ControlBase(owner),
      mAcceleration(velocity),
      mFallTime(0),
      mReturnPosition(0.0f, 0.0f, 0.0f),
      mFallSpeed(5.0f),
      mStuck(false),
      mUnk2D(false),
      mStuckTime(0) {
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_DROP_DOWN);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotionSpeed(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SKM00C, 0.0f, 0, 0, 0.1f, 1);

    mStartInertia = mOwner->GetInertia();
    mAcceleration.y = 0.0f;
    mReturnPosition = owner->GetPosition() - velocity * 5.0f - mOwner->mVelocity * 3.0f;

    atn::Vector3 newVelocity(mOwner->mVelocity);
    newVelocity.y += -0.015f;
    mOwner->SetVelocity(newVelocity);
}

int ControlDropDown::Execute() {
    float move = 0.0f;
    float speed = 1.0f;
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetModel()->GetMotionNo(0) == MOTION_ID::CH_SKM00C) {
        mFallTime++;
        if (mOwner->mVelocity.y > -0.01f) {
            model->SetMotion(0, MOTION_ID::CH_SKM00D, 0.0f, 0, 0, 0.1f, 1);
            if (!mOwner->GetInWater() && GameVoice::instance_ != 0 && (rand() % 2) == 0) {
                GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_CLIMB_OVER_LAND, 0, 1.0f, 10.0f);
            }
        } else {
            atn::Vector3 newVelocity(mOwner->mVelocity);
            newVelocity.x += mAcceleration.x;
            newVelocity.y += mAcceleration.y;
            newVelocity.z += mAcceleration.z;
            mOwner->mVelocity = newVelocity;
        }

        if (!mOwner->IsEnemy() && GameTask::Order() != 0 && GameTask::Order()->IsQueriedTask()) {
            atn::Vector3 diff = mOwner->GetPosition() - mReturnPosition;
            bool fell = diff.y < -500.0f;
            if (mStuckTime > (MP::Manager2::Instance() != 0 ? 25 : 45)) {
                if (MP::Manager2::Instance() != 0) {
                    model->SetMotion(0, MOTION_ID::CH_SKM00D, 0.0f, 0, 0, 0.1f, 1);
                    if (!mOwner->GetInWater() && GameVoice::instance_ != 0 && (rand() % 2) == 0) {
                        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_CLIMB_OVER_LAND, 0, 1.0f,
                                                              10.0f);
                    }
                    mUnk2D = true;
                } else {
                    fell = true;
                }
            }

            if (mOwner->IsPlayer() && !fell) {
                atn::Vector3 start;
                atn::Vector3 end;
                end = start = mOwner->GetPosition();
                end.y -= 500.0f;
                if (!mOwner->IsWall(start, end)) {
                    fell = true;
                    for (int i = 0; i < 4; i++) {
                        atn::Matrix3x4 mtx = atn::RotMatrixY(((float)M_PI / 2.0f) * i);
                        end = start = mOwner->GetPosition() + mtx * atn::Vector3(0.0f, 0.0f, 2.0f);
                        end.y -= 500.0f;
                        if (mOwner->IsWall(start, end)) {
                            fell = false;
                            break;
                        }
                    }
                }
            }

            if (fell && !GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_GROUND_CHECK_OFF)) {
                mOwner->SetPosition(mReturnPosition);
                mOwner->SetVelocity(atn::constant::VEC3_ZERO);
                mAcceleration = atn::constant::VEC3_ZERO;
                if (!mOwner->IsPlayer()) {
                    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                    if (player != 0) {
                        atn::Matrix3x4 randRot =
                            atn::RotMatrixY((2.0f * (float)M_PI) * RANDOM_RATE());
                        mOwner->SetPosition(player->GetPosition() +
                                            (player->GetDirection().GetTransformed(randRot)) * 5.0f);
                    }
                } else {
                    if (atn::ColliList::instance_ != 0) {
                        atn::Vector3 forward = mOwner->GetDirection();
                        atn::Vector3 up(0.0f, 1.0f, 0.0f);
                        atn::Vector3 side = up.Cross(forward);
                        if (!(fabsf(side.GetSquareLength()) < FLT_EPSILON)) {
                            side.Normalize();
                        }
                        atn::ColliResult entry;
                        for (int i = 0; i < 4; i++) {
                            float dist = 30.0f * (i + 1);
                            if (atn::ColliList::instance_->FindSegmentHit(&entry, mReturnPosition + up * dist,
                                                             mReturnPosition + forward * dist - (up * dist) * 2.0f,
                                                             atn::ColliList::QUERY_NO_CHARA, 0,
                                                             0) &&
                                entry.mNormal.Dot(up) >= 0.8660254f) {
                                mOwner->SetPosition(entry.mPosition);
                                break;
                            }
                            if (atn::ColliList::instance_->FindSegmentHit(&entry, mReturnPosition + up * dist,
                                                             mReturnPosition - forward * dist - (up * dist) * 2.0f,
                                                             atn::ColliList::QUERY_NO_CHARA, 0,
                                                             0) &&
                                entry.mNormal.Dot(up) >= 0.8660254f) {
                                mOwner->SetPosition(entry.mPosition);
                                break;
                            }
                            if (atn::ColliList::instance_->FindSegmentHit(&entry, mReturnPosition + up * dist,
                                                             mReturnPosition + side * dist - (up * dist) * 2.0f,
                                                             atn::ColliList::QUERY_NO_CHARA, 0,
                                                             0) &&
                                entry.mNormal.Dot(up) >= 0.8660254f) {
                                mOwner->SetPosition(entry.mPosition);
                                break;
                            }
                            if (atn::ColliList::instance_->FindSegmentHit(&entry, mReturnPosition + up * dist,
                                                             mReturnPosition - side * dist - (up * dist) * 2.0f,
                                                             atn::ColliList::QUERY_NO_CHARA, 0,
                                                             0) &&
                                entry.mNormal.Dot(up) >= 0.8660254f) {
                                mOwner->SetPosition(entry.mPosition);
                                break;
                            }
                        }
                    }

                    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
                    if (scene != 0) {
                        int pointNo = scene->FindMovePoint(mOwner->GetPosition(), 0, 0, 0, -1.0f, 0);
                        if (pointNo > 0) {
                            mOwner->SetPosition(scene->GetRandomMovePosition(pointNo));
                        }
                    }
                }
            }
        }
    } else {
        bool done = mFallTime < 8;
        if (model->GetMotion(MOTION_ID::CH_SKM00D) == 0 ||
            model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 5.0f) {
            done = true;
        }
        if (mOwner->IsPlayer() && mOwner->GetStickLength() > 0.6f) {
            if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 5.0f) {
                done = true;
            }
        }
        if (done) {
            CharaTask* owner = mOwner;
            if (owner->IsEnemy() || owner->IsFriend()) {
                owner->mPrevSkill = owner->GetSkill();
                owner->mSkill = 0;
                mOwner->ClearAiAction(0, 1, 1, 1);
            }
            return 1;
        }
        move = 0.3f * mAcceleration.GetLength();
    }

    atn::Vector3 prevPos(mOwner->GetPosition());
    mOwner->ControlActionSub(move, mOwner->GetRotation(), speed, mStuck);

    float diffY = prevPos.y - mOwner->GetPosition().y;
    mFallSpeed = mFallSpeed + (diffY - mFallSpeed) * 0.4f;
    if (mFallSpeed < 0.3f * atn::RenderConfig::Order()->GetFrameStep()) {
        mStuck = true;
        mStuckTime++;
    }

    if (model->GetMotionNo(0) == MOTION_ID::CH_SKM00C) {
        atn::Vector3 start(prevPos);
        atn::Vector3 end(mOwner->GetPosition());
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->PlaySplash(start, end, mOwner->GetCollisionRadius());
        }
    }

    return 0;
}

ControlDropDownQuadruped::ControlDropDownQuadruped(CharaTask* owner, const atn::Vector3& velocity)
    : ControlDropDown(owner, velocity) {}

int ControlDropDownQuadruped::Execute() {
    float move = 0.0f;
    float speed = 1.6f;
    atn::Model* model = mOwner->GetModel();
    if (mOwner->GetModel()->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        CharaTask* owner = mOwner;
        if (owner->IsEnemy() || owner->IsFriend()) {
            owner->mPrevSkill = owner->GetSkill();
            owner->mSkill = 0;
            mOwner->ClearAiAction(0, 1, 1, 1);
        }
        return 1;
    }
    if (model->GetMotionFrame(0) <= 14.0f) {
        CharaTask* owner = mOwner;
        atn::Vector3 newVelocity(owner->mVelocity);
        newVelocity.x += mAcceleration.x;
        newVelocity.y += mAcceleration.y;
        newVelocity.z += mAcceleration.z;
        owner->mVelocity = newVelocity;
        move = 1.0f;
    }
    atn::Vector3 position(mOwner->GetPosition());  // the original makes this copy and does not use it
    mOwner->ControlActionSub(move, mOwner->GetRotation(), speed, 0);
    return 0;
}

}  // namespace chr
