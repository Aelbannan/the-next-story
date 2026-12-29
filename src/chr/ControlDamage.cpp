#include "chr/ControlDamage.h"

#include <boost/bind.hpp>

#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "MP/Manager2.h"
#include "atn/ColliBase.h"
#include "atn/Color.h"
#include "atn/File.h"
#include "atn/IRender.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/Scene.h"
#include "chr/ControlExtern.h"
#include "db/ColliAttrTable.h"
#include "gmk/ScriptParam.h"
#include "revolution/mtx.h"

namespace chr {

static const char* const sHitSeNames[] = {"SE_BTCOM_016", "SE_BTCOM_017", "SE_BTCOM_018", 0};

ControlDamage::ControlDamage(CharaTask* owner, const atn::Vector3& direction, int motionNo) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_DAMAGE);
    atn::Model* model = mOwner->GetModel();
    atn::Vector3 normal = direction.GetNormalize();
    atn::Vector3 velocity(direction);
    velocity.y *= 0.3f;
    mOwner->SetPushVelocity(velocity);
    int fromBehind = 0;
    if (normal.Dot(mOwner->GetDirection()) > cosf((float)M_PI / 6.0f)) {
        mRotation = atn::GetRotationFromDirection(normal);
        fromBehind = 1;
    } else {
        mRotation = atn::GetRotationFromDirection(-normal);
    }
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    if (fromBehind) {
        motionNo = MOTION_ID::CH_DMA02;
    } else if (motionNo == -1) {
        if (direction.GetSquareLength() > 25.0f) {
            motionNo = MOTION_ID::CH_DMA01_02;
        } else {
            motionNo = rand() % 2 == 0 ? MOTION_ID::CH_DMA00 : MOTION_ID::CH_DMA00_01;
        }
    } else if (direction.GetSquareLength() > 25.0f) {
        if (motionNo == MOTION_ID::CH_DMA00) {
            motionNo = MOTION_ID::CH_DMA01_02;
        } else if (motionNo == MOTION_ID::CH_DMA00_01) {
            motionNo = MOTION_ID::CH_DMA01_02;
        }
    }
    if (model->GetMotion(motionNo) == 0) {
        motionNo = MOTION_ID::CH_DMA00;
    }
    model->SetMotion(0, motionNo, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (MP::Manager2::instance_ != 0) {
        model->SetMotionSpeed(0, 1.2f);
    }
    mTimer = 2.0f * model->GetMotionEndFrame(0);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_DAMAGE_1, 0, 1.0f, 10.0f);
    }
}

int ControlDamage::Execute() {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if ((model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) && mOwner->mVelocity.y > -0.01f) || mTimer <= 0.0f) {
        result = 1;
    }
    mOwner->MoveWithTurn(0.0f, mRotation, mOwner->mMoveSpeed, 0);
    return result;
}

ControlGuard::ControlGuard(CharaTask* owner, const atn::Vector3& direction, CharaTask* attacker, float speed)
    : ControlBase(owner), mAttacker(attacker) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GUARD);
    atn::Model* model = mOwner->GetModel();
    atn::Vector3 velocity = direction * speed;
    velocity.y *= 0.0f;
    mOwner->SetPushVelocity(velocity);
    mOwner->StopMove();
    if (direction.GetSquareLength() > 0.0001f) {
        mRotation = atn::GetRotationFromDirection((-direction).GetNormalize());
    } else {
        mRotation = mOwner->GetRotation();
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, mOwner->GetBaseMotions(CharaTask::BASE_MOTION_GUARD_DAMAGE), 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    mTimer = 2.0f * model->GetMotionEndFrame(0);
}

int ControlGuard::Execute() {
    float step = atn::RenderConfig::instance_->GetFrameStep();
    mTimer = mTimer - step;
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if ((model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) && mOwner->mVelocity.y > -0.01f) || mTimer <= 0.0f) {
        result = 1;
    }
    mOwner->MoveWithTurn(0.0f, mRotation, mOwner->mMoveSpeed, 0);
    return result;
}

ControlAvoid::ControlAvoid(CharaTask* owner, const atn::Vector3& direction) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_AVOID);
    atn::Model* model = mOwner->GetModel();
    mOwner->StopMove();
    if (direction.GetSquareLength() > 0.0001f) {
        mRotation = atn::GetRotationFromDirection((-direction).GetNormalize());
    } else {
        mRotation = mOwner->GetDirection();  // BUG: GetRotation is meant, as in ControlGuard
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_AVA02, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_STEP_1, 0, 1.0f, 10.0f);
    }
}

int ControlAvoid::Execute() {
    int result = 0;
    if (mOwner->GetModel()->GetMotionFrame(0) >= mOwner->GetModel()->GetMotionEndFrame(0) &&
        mOwner->mVelocity.y > -0.01f) {
        result = 1;
    }
    mOwner->MoveWithTurn(0.0f, mRotation, mOwner->mMoveSpeed, 0);
    return result;
}

ControlKnockdown::ControlKnockdown(CharaTask* owner, const atn::Vector3& direction, int motionNo, int hitGimmick)
    : ControlBase(owner), mStepFrame(0), mStep(STEP_THROWN), mPushEndFrame(999999.0f), mHitGimmick(hitGimmick),
      mCheckWall(1),
      mCheckWater(1) {
    int wasThrownAway = 0;
    if (owner->GetCtrlModeSub() == CharaTask::CTRL_SUB_THROWN_AWAY) {
        wasThrownAway = 1;
    }
    owner->SetCtrlModeSub(CharaTask::CTRL_SUB_KNOCKDOWN);
    atn::Model& model = *mOwner->GetModel();
    atn::Vector3 velocity(direction);
    velocity.y *= 0.3f;
    mOwner->SetPushVelocity(velocity);
    mRotation = atn::GetRotationFromDirection((-velocity).GetNormalize());
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    model.SetActiveSetNum(1);
    model.SetMotionWeight(0, 1.0f);
    if (motionNo >= 0 && model.GetMotion(motionNo) == 0) {
        motionNo = -1;
    }
    if (motionNo < 0) {
        int no = rand() % 3;
        if (wasThrownAway) {
            model.SetMotion(0, MOTION_ID::CH_DDA00A02, 0.0f, 0, 0, 0.1f, 1);
        } else if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            if (model.GetMotion(MOTION_ID::CH_DDA00A + no) != 0) {
                model.SetMotion(0, MOTION_ID::CH_DDA00A + no, 0.0f, 0, 0, 0.1f, 1);
            } else {
                model.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
            }
        } else {
            // BUG: tests the motion behind the one that is played.
            if (model.GetMotion(MOTION_ID::CH_DMA03A01 + no) != 0) {
                model.SetMotion(0, MOTION_ID::CH_DMA03A + no, 0.0f, 0, 0, 0.1f, 1);
            } else {
                model.SetMotion(0, MOTION_ID::CH_DMA03A, 0.0f, 0, 0, 0.1f, 1);
            }
        }
    } else {
        model.SetMotion(0, motionNo, 0.0f, 0, 0, 0.1f, 1);
        mCheckWall = 0;
    }
    if (mOwner->GetCharaId() == db::CHARA_ID_BLACK_WIDOW) {
        model.SetMotionSpeed(0, 3.0f);
    } else {
        model.SetMotionSpeed(0, 1.0f);
    }
    if (model.GetMotionNo(0) == MOTION_ID::CH_DMA03A02 || model.GetMotionNo(0) == MOTION_ID::CH_DDA00A02) {
        mOwner->SetMotionMoveFlags(1, 0, 0);
    }
    const atn::Motion* motion = model.GetMotion(model.GetMotionNo(0));
    if (motion != 0) {
        std::string name = atn::FileGetLeaf(motion->GetName());
        if (name == "na000_dma03a_00.motion") {
            mPushEndFrame = 20.0f;
        } else if (name == "na000_dma03a_01.motion") {
            mPushEndFrame = 40.0f;
        } else if (name == "na000_dma03a_03.motion") {
            mPushEndFrame = 35.0f;
        }
    }
    if (GameVoice::instance_ != 0 && !mOwner->GetRemote()) {
        if (mOwner->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            GameVoice::instance_->PlayBattleVoice(owner, db::VoiceTable::VOICE_DEATH_1, 0, 1.0f, 10.0f);
            if (mOwner->IsPlayer() && GameTask::instance_ != 0 &&
                !GameTask::instance_->GetGlobalFlag(TUTORIAL_DOWN_AND_KO)) {
                GameTask::instance_->SetGlobalFlag(TUTORIAL_DOWN_AND_KO, 1, 0);
            }
        } else if (rand() % 2 == 0) {
            GameVoice::instance_->PlayBattleVoice(owner, db::VoiceTable::VOICE_DOWN_1, 0, 1.0f, 10.0f);
        }
    }
}

int ControlKnockdown::Execute() {
    int result = 0;
    atn::Model* model = mOwner->GetModel();
    if (IsEnd()) {
        mOwner->SetMotionMoveFlags(0, 0, 0);
        result = 1;
    }
    switch (mStep) {
    case STEP_THROWN:
        if (model->GetMotionFrame(0) > mPushEndFrame) {
            mOwner->SetPushVelocity(atn::Vector3(0.0f, 0.0f, 0.0f));
        }
        if (mCheckWall != 0 && model->GetMotion(MOTION_ID::CH_DMA04A) != 0) {
            atn::Vector3 start(mOwner->GetPosition());
            start.y += mOwner->mColliSphere.mRadius;
            atn::Vector3 end(0.0f, 0.0f, 2.0f + mOwner->mColliSphere.mRadius);
            atn::Matrix3x4 matrix = atn::RotMatrix('y', 3.1415927f + mRotation.y);
            end.Transform(matrix);
            end += start;
            atn::ColliResult entry;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0)) {
                if ((entry.mOwner->GetFlags() & atn::ColliBase::FLAG_GIMMICK) == atn::ColliBase::FLAG_GIMMICK &&
                    mHitGimmick != 0) {
                    GimmickCommon* gimmick = static_cast<GimmickCommon*>(entry.mOwner->GetOwner());
                    if (gimmick->GetKind() == GimmickCommon::KIND_FRAGILE_OBJECT && gimmick->IsDamageable() != 0) {
                        gmk::ScriptParam param;
                        param.mState = 4;
                        gimmick->ScriptTrigger(&param);
                    }
                }
                if ((entry.mFlags & atn::ColliResult::HIT_STEEP) != atn::ColliResult::HIT_STEEP) {
                    model->SetMotion(0, MOTION_ID::CH_DMA04C, 0.0f, 0, 0, 0.1f, 1);
                    mStepFrame = 0;
                    mStep = STEP_HIT_WALL;
                    if (mOwner->GetCollisionRadius() < 10.0f) {
                        atn::SE::Play(sHitSeNames[1], mOwner->GetPosition(), 1.0f, 0, -1);
                    } else {
                        atn::SE::Play(sHitSeNames[2], mOwner->GetPosition(), 1.0f, 0, -1);
                    }
                }
            }
        }
        mStepFrame++;
        break;
    case STEP_HIT_WALL:
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            model->SetMotion(0, MOTION_ID::CH_DMA04D, 0.0f, 1, 0, 0.1f, 1);
            mStep = STEP_FALLING;
        } else {
            atn::Vector3 velocity(mOwner->GetVelocity());
            velocity.y = 0.0f;
            mOwner->SetVelocity(velocity);
        }
        break;
    case STEP_FALLING:
        if (mOwner->mVelocity.y > -0.1f) {
            atn::Vector3 start(mOwner->GetPosition());
            atn::Vector3 end(mOwner->GetPosition());
            start.y += 3.0f;
            end.y -= 3.0f;
            if (mOwner->IsWall(start, end)) {
                model->SetMotion(0, MOTION_ID::CH_DMA04A, 0.0f, 1, 0, 0.1f, 1);
                mStepFrame = 0;
                mStep = STEP_LANDED;
            }
        }
        mStepFrame++;
        break;
    case STEP_LANDED:
        mStepFrame++;
        break;
    }
    if (mCheckWater != 0) {
        int motionNo = model->GetMotionNo(0);
        float frame = model->GetMotionFrame(0);
        int landed = 0;
        if (motionNo == MOTION_ID::CH_DDA00A || motionNo == MOTION_ID::CH_DMA03A) {
            if (frame >= 12.0f) {
                landed = 1;
            }
        } else if (motionNo == MOTION_ID::CH_DDA00A01 || motionNo == MOTION_ID::CH_DMA03A01) {
            if (frame >= 26.0f) {
                landed = 1;
            }
        } else if (motionNo == MOTION_ID::CH_DDA00A02 || motionNo == MOTION_ID::CH_DMA03A02) {
            if (frame >= 26.0f) {
                landed = 1;
            }
        }
        if (landed) {
            mCheckWater = 0;
            atn::Vector3 start(mOwner->GetPosition());
            atn::Vector3 end(start);
            const atn::Matrix3x4* node = mOwner->GetModel()->GetNodeMatrix("spine1");
            if (node == 0) {
                node = mOwner->GetModel()->GetNodeMatrix("hips");
            }
            if (node != 0) {
                start = node->GetTranslation();
                end = start;
                end.y -= 5.0f;
            } else {
                start.y += 3.0f;
                end.y -= 3.0f;
            }
            atn::ColliResult entry;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) &&
                entry.mAttribute != 0) {
                if ((entry.mAttribute->mId >= COLLI_ATTR_WATER && entry.mAttribute->mId <= COLLI_ATTR_MUDDY_WATER) ||
                    (entry.mAttribute->mId >= COLLI_ATTR_WATER_KNEE &&
                     entry.mAttribute->mId <= COLLI_ATTR_WATER_WAIST)) {
                    atn::Vector3 position(entry.mPosition);
                    if (mOwner->GetModel()->GetScene() != 0) {
                        position.y = -mOwner->GetModel()->GetScene()->mReflectPlane.mDistance *
                                         mOwner->GetModel()->GetScene()->mReflectPlane.mNormal.y + 0.01f;
                    }
                    BattleTask::instance_->PlayApplyEfp(0x7D7, 0, 0, 0, entry.mPosition, mOwner->GetRotation(), 1.0f,
                                                        atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
                    BattleTask::instance_->PlayExplodeSe(0x7D7, entry.mPosition, 1.0f);
                }
            }
        }
    }
    mOwner->MoveWithTurn(0.0f, mRotation, mOwner->mMoveSpeed, 0);
    return result;
}

int ControlKnockdown::IsEnd() const {
    if (mStepFrame > 0x5A) {
        return 1;
    }
    atn::Model* model = mOwner->GetModel();
    switch (mStep) {
    case STEP_THROWN:
        return model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) && mOwner->mVelocity.y > -0.01f;
    case STEP_LANDED:
        return mStepFrame > 0xF;
    }
    return 0;
}

boost::function<void()> ControlKnockdown::GetNextFunc() const {
    if (mNextFunction) {
        return mNextFunction;
    }
    return boost::bind(&CharaTask::StartGetUp, mOwner);
}

void ControlKnockdown::Cancel() {
    if (mOwner->IsLiving()) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    mOwner->SetMotionMoveFlags(0, 0, 0);
}

ControlGetUp::ControlGetUp(CharaTask* owner) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GET_UP);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    int motionNo = model->GetMotionNo(0);
    if (motionNo == MOTION_ID::CH_DMA04A || motionNo == MOTION_ID::CH_DMA04B_01) {
        model->SetMotion(0, MOTION_ID::CH_DMA04B, 0.0f, 0, 0, 0.1f, 1);
    } else if (motionNo == MOTION_ID::CH_DMA03A02 || motionNo == MOTION_ID::CH_DDA00A02 ||
               motionNo == MOTION_ID::CH_DDS09_00) {
        model->SetMotion(0, MOTION_ID::CH_DMA03B02, 1.0f, 0, 0, 0.1f, 1);
    } else {
        model->SetMotion(0, MOTION_ID::CH_DMA03B, 0.0f, 0, 0, 0.1f, 1);
    }
    model->SetMotionSpeed(0, mOwner->IsPlayer() ? 1.3f : 1.0f);
    mOwner->SetPushVelocity(atn::Vector3(0.0f, 0.0f, 0.0f));
}

int ControlGetUp::Execute() {
    int result = 0;
    if (mOwner->GetModel()->GetMotionFrame(0) >= mOwner->GetModel()->GetMotionEndFrame(0)) {
        result = 1;
        if (mOwner->IsPlayer() && MP::Manager2::instance_ != 0 &&
            MP::Manager2::instance_->GetMode() != MP::GAME_MODE_RAID) {
            MP::Manager2::instance_->GivePlaceItem();
        }
    }
    mOwner->MoveWithTurn(0.0f, mOwner->GetRotation(), mOwner->mMoveSpeed, 0);
    return result;
}

ControlRevival::ControlRevival(CharaTask* owner, int time) : ControlBase(owner), mTimer(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_REVIVAL);
    mOwner->GetModel()->SetMotionSpeed(0, 0.0f);
}

int ControlRevival::Execute() {
    int result = 0;
    if (--mTimer < 0) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mOwner->ClearAiAction(0, 1, 1, 1);
        result = 1;
    }
    return result;
}

boost::function<void()> ControlRevival::GetNextFunc() const {
    if (!mOwner->IsPlayer() && mOwner->GetPrevCtrlMode() != CharaTask::CONTROL_MODE_POINT_MOVE) {
        return DoubleFunction(boost::bind(&CharaTask::ResetControl, mOwner, false, false, false),
                              boost::bind(&CharaTask::StartGetUp, mOwner));
    }
    return boost::bind(&CharaTask::StartGetUp, mOwner);
}

void ControlRevival::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

void ControlRevival::UpdateMotionCallback() {
    mOwner->GetModel()->mMotionBuffers[mOwner->GetReferenceNodeNo()].mTranslation.Set(0.0f, 0.0f, 0.0f);
}

ControlRevivalSkelton::ControlRevivalSkelton(CharaTask* owner, int time) : ControlBase(owner), mTime(time) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_REVIVAL);
    atn::Model* model = mOwner->GetModel();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, MOTION_ID::CH_SK04A, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionFrame(0, model->GetMotionEndFrame(0));
    model->SetMotionSpeed(0, -1.0f);
}

int ControlRevivalSkelton::Execute() {
    int result = 0;
    if (mOwner->GetModel()->GetMotionFrame(0) <= 0.0f) {
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mOwner->ClearAiAction(0, 1, 1, 1);
        result = 1;
    }
    return result;
}

boost::function<void()> ControlRevivalSkelton::GetNextFunc() const {
    return boost::bind(&CharaTask::ResetControl, mOwner, false, false, false);
}

void ControlRevivalSkelton::Cancel() { mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE); }

ControlFallDead::ControlFallDead(CharaTask* owner, const atn::Vector3& newRotation) : ControlBase(owner) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_FALL_DEAD);
    atn::Model* model = mOwner->GetModel();
    mTimer = 45;
    mDirection.Set(0.0f, 0.0f, 1.0f);
    mDirection.Transform(atn::RotMatrixY(newRotation.y));
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    if (fabsf(atn::NormalizeAngle(newRotation.y - mOwner->GetRotation().y)) < (float)M_PI / 2.0f) {
        model->SetMotion(0, MOTION_ID::CH_DMA05A, 0.0f, 0, 0, 0.1f, 1);
        mOwner->SetRotation(newRotation);
    } else {
        model->SetMotion(0, MOTION_ID::CH_DMA05B, 0.0f, 0, 0, 0.1f, 1);
        atn::Vector3 rotation(newRotation);
        rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
        mOwner->SetRotation(rotation);
    }
    model->SetMotionSpeed(0, 1.0f);
    mStep = STEP_START;
    mPrevColliEnd = mOwner->GetColliCapsule()->GetEnd();
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_DEATH_1, 0xF, 1.0f, 10.0f);
    }
}

int ControlFallDead::Execute() {
    int landed = 0;
    atn::Model* model = mOwner->GetModel();
    if (mStep != STEP_END) {
        atn::Vector3 start(mOwner->GetColliCapsule()->GetEnd());
        atn::Vector3 end(start);
        end.y -= mOwner->GetColliCapsule()->GetShape().mRadius;
        end.y += mOwner->mVelocity.y;
        atn::ColliResult entry;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                          mOwner->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                                                          0) &&
            mOwner->CheckFlag(CharaTask::CHARA_FLAG_SURVIVE_WATER) &&
            entry.mAttribute != 0 && entry.mAttribute->mId == COLLI_ATTR_UNDERWATER) {
            mOwner->ClearAiAction(0, 1, 1, 1);
            return 1;
        }
    }
    if (mStep == STEP_START) {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0) - 1.0f) {
            model->SetMotionSpeed(0, 0.0f);
            atn::Vector3 velocity(mOwner->GetVelocity());
            velocity.y = mOwner->GetColliCapsule()->GetEnd().y - mPrevColliEnd.y;
            mOwner->SetVelocity(velocity);
            mStep = STEP_FALLING;
        }
        atn::Vector3 position(mOwner->GetPosition());
        position += mDirection * 0.2f;
        position.y += -34.0f / model->GetMotionEndFrame(0);
        mOwner->SetPosition(position);
    } else if (mStep == STEP_FALLING) {
        mTimer--;
        if (landed || mTimer <= 0) {
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->ExecDeadDamage(0, mOwner, atn::Vector3(0.0f, -1.0f, 0.0f));
            }
            model->SetMotion(0, MOTION_ID::CH_DMA05D, 0.0f, 0, 0, 0.1f, 1);
            model->SetMotionSpeed(0, 1.0f);
            mStep = STEP_END;
        } else {
            atn::Vector3 position(mOwner->GetPosition());
            position.y += mOwner->mVelocity.y;
            mOwner->SetPosition(position);
        }
    } else {
        if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
            return 1;
        }
        mOwner->ControlActionSub(0.0f, mOwner->GetRotation(), 1.0f, 1);
    }
    if (mStep != STEP_END) {
        atn::Vector3 from(mPrevColliEnd);
        atn::Vector3 to(mOwner->GetColliCapsule()->GetEnd());
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->PlaySplash(from, to, mOwner->GetCollisionRadius());
        }
    }
    mPrevColliEnd = mOwner->GetColliCapsule()->GetEnd();
    return 0;
}

int ControlFallDead::IsEnd() const {
    int result = 0;
    const atn::Model* model = mOwner->GetModel();
    if (mStep == STEP_END && model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    return result;
}

ControlGuarded::ControlGuarded(CharaTask* owner, int noPush) : ControlBase(owner), mNoPush(noPush) {
    owner->SetCtrlModeSub(noPush ? CharaTask::CTRL_SUB_DAMAGE : CharaTask::CTRL_SUB_GUARDED);
    atn::Model* model = mOwner->GetModel();
    mOwner->StopMove();
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, noPush ? MOTION_ID::CH_DMA12 : MOTION_ID::CH_DMA12_01, 0.0f, 0, 0, 0.1f, 1);
    model->SetMotionSpeed(0, 1.0f);
    if (!mOwner->IsEnemy()) {
        atn::SE::Play(sHitSeNames[0], mOwner->GetPosition(), 1.0f, 0, -1);
    }
}

int ControlGuarded::Execute() {
    atn::Model* model = mOwner->GetModel();
    int result = 0;
    if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
        result = 1;
    }
    if (mNoPush == 0 && model->GetMotionFrame(0) < 25.0f) {
        atn::Vector3 back = -mOwner->GetDirection();
        mOwner->SetPushVelocity(back * 0.33f);
    }
    mOwner->MoveWithTurn(0.0f, mOwner->GetRotation(), mOwner->mMoveSpeed, 0);
    return result;
}

ControlDamageLastOne::ControlDamageLastOne(CharaTask* owner, const atn::Vector3& direction, int type)
    : ControlBase(owner), mKind(type) {
    mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_DAMAGE_LAST_ONE);
    atn::Model* model = mOwner->GetModel();
    atn::Vector3 normal = direction.GetNormalize();
    atn::Vector3 velocity(direction);
    velocity.y *= 0.3f;
    mOwner->SetPushVelocity(velocity);
    mRotation = atn::GetRotationFromDirection(-normal);
    mOwner->ClearChant();
    if (mOwner->GetAttractHate() && GameTask::instance_ != 0) {
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_GATHERING_DOWN);
    }
    mOwner->EndAttractHate(1);
    if (mOwner->GetHide()) {
        mOwner->EndHide();
    }
    if (mOwner->GetCrouch()) {
        mOwner->SetCrouch(0);
    }
    if (mOwner->GetGuard()) {
        mOwner->SetGuard(0);
    }
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    switch (mKind) {
    case 9:
    case 10:
    case 12:
        model->SetMotion(0, MOTION_ID::CH_DDS09_00, 0.0f, 0, 1, 0.1f, 1);
        break;
    case CharaTask::ATTACKED_SPECIAL_THROWN_AWAY:
        model->SetMotion(0, MOTION_ID::CH_DDS09_02, 0.0f, 0, 1, 0.1f, 1);
        mPushVelocity.Set(-10.0f, 0.0f, -25.0f);
        mPushVelocity.Transform(atn::RotMatrixY(mRotation.y));
        float scale = 0.04f;
        mPushVelocity *= scale;
        break;
    }
    model->SetMotionSpeed(0, 1.0f);
    if (GameVoice::instance_ != 0 && rand() % 2 == 0) {
        GameVoice::instance_->PlayBattleVoice(mOwner, db::VoiceTable::VOICE_DAMAGE_1, 0, 1.0f, 10.0f);
    }
}

int ControlDamageLastOne::Execute() {
    atn::Model& model = *mOwner->GetModel();
    if (IsEnd()) {
        return 1;
    }
    switch (mKind) {
    case 10:
    case 12:
        if (model.GetMotionNo(0) == MOTION_ID::CH_DDS09_00) {
            model.SetMotionSpeed(0, 0.8f);
            if (model.GetMotionFrame(0) >= 12.0f) {
                model.SetMotion(0, MOTION_ID::CH_DMA12, 0.0f, 0, 1, 0.1f, 1);
                model.SetMotionSpeed(0, 1.0f);
            }
        } else if (model.GetMotionNo(0) == MOTION_ID::CH_DMA12) {
            if (model.GetMotionFrame(0) >= 23.0f) {
                model.SetMotion(0, MOTION_ID::CH_DDA00A02, 0.0f, 0, 1, 0.2f, 1);
                atn::Vector3 velocity = mOwner->GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                velocity = -mOwner->GetDirection() * 6.0f - velocity * 2.0f;
                mOwner->SetPushVelocity(velocity);
            }
        }
        break;
    case CharaTask::ATTACKED_SPECIAL_THROWN_AWAY:
        if (model.GetMotionFrame(0) > 30.0f && model.GetMotionFrame(0) < 54.0f) {
            mOwner->SetPushVelocity(mPushVelocity);
            mOwner->SetVelocity(atn::Vector3(0.0f, 0.0f, 0.0f));
        }
        break;
    }
    mOwner->MoveWithTurn(0.0f, mRotation, mOwner->mMoveSpeed, 0);
    return 0;
}

int ControlDamageLastOne::IsEnd() const {
    atn::Model* model = mOwner->GetModel();
    if (mKind == 10 || mKind == 12) {
        return model->GetMotionNo(0) == MOTION_ID::CH_DDA00A02 &&
               model->GetMotionFrame(0) >= model->GetMotionEndFrame(0);
    }
    return model->GetMotionFrame(0) >= model->GetMotionEndFrame(0);
}

boost::function<void()> ControlDamageLastOne::GetNextFunc() const {
    return boost::bind(&CharaTask::StartGetUp, mOwner);
}

}  // namespace chr
