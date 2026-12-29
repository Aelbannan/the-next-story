#include "GameActionCamera.h"

#include "CharaTask.h"
#include "Config.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "GameVoice.h"
#include "MP/Manager2.h"
#include "MenuCommonTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"
#include "db/CharaParam.h"
#include "db/Skill.h"

// 0x80378474
GameActionCamera::GameActionCamera()
    : mIsRunning(0), mCharaPosition(0.0f, 0.0f, 0.0f), mCharaRotation(0.0f, 0.0f, 0.0f), mXsca(0), mNextXsca(0),
      mGameCamera(0), mIsBirdView(0), mMotionChara(0), mDistanceOffset(0.0f), mMinFrame(0.0f), mCheckCollision(0) {
    mCharaInfoIndex = 0;
    mIsMessageStarted = 0;
    mCamera.SetAspectRate(atn::GraphicsDevice::instance_->GetAspect());
    mAngleOfView = 50.0f * (float)M_PI / 180.0f;
    mLength = 25.0f;
    mTargetRatio = 0.5f;
    mOffsetY = 12.0f;
    atn::MindowsFolder* folder = mMindows.CreateFolder("FinishCamera");
    folder->AddFloat("Length", &mLength, 0.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddFloat("TargetRatio", &mTargetRatio, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("OffsetY", &mOffsetY, 0.0f, 100.0f, 1.0f, 0, 0);
    folder->AddRadian("AngleOfView", &mAngleOfView, 0.0f, 360.0f, 1.0f, 0, 0);
}

// 0x80378610
void GameActionCamera::SetTarget(int type, CharaTask* chara, const atn::Vector3& position) {
    mType = type;
    mChara = chara;
    mTargetPosition = position;
    mTargetPosition.y += mOffsetY;
    mCharaPosition = chara->GetPosition();
    mCharaRotation = chara->GetRotation();
}

// 0x8037865C
void GameActionCamera::AddChara(CharaTask* chara, const atn::Vector3& position, const atn::Vector3& rotation,
                                int skillNum) {
    CharaInfo info;
    info.mChara = chara;
    info.mPosition = position;
    info.mRotation = rotation;
    info.mSkillNum = skillNum;
    if (!mCharaInfos.full()) {
        mCharaInfos.push_back(info);
    }
}

// 0x803786F0
void GameActionCamera::ClearCharas() {
    mCharaInfos.clear();
}

// 0x803786FC
void GameActionCamera::Start(int frame) {
    atn::Vector3 position;
    atn::Vector3 target;
    atn::Vector3 hit;
    float angle = mAngleOfView;
    mIsRunning = 1;
    mCheckCollision = 0;
    switch (mType) {
    case TYPE_HIT:
        target = mCharaPosition;
        target.y += 6.0f + mOffsetY;
        position.Set(0.0f, 0.0f, mLength);
        position.Transform(
            atn::RotMatrixY(1.2f * (float)M_PI + mCharaRotation.y - 0.4f * (float)M_PI * RANDOM_RATE()));
        position += target;
        if (atn::ColliList::instance_->FindSegmentHitPosition(&hit, target, position, atn::ColliList::QUERY_NO_CHARA, 0,
                                                              0)) {
            position = hit;
        }
        break;
    case TYPE_CHARA:
        target = mChara->GetPosition();
        target.y += mOffsetY;
        position.Set(0.0f, 0.0f, mLength);
        position.Transform(atn::RotMatrixY(2.0f * (float)M_PI * RANDOM_RATE()));
        position += target;
        if (atn::ColliList::instance_->FindSegmentHitPosition(&hit, target, position, atn::ColliList::QUERY_NO_CHARA, 0,
                                                              0)) {
            position = hit;
        }
        break;
    case TYPE_2:
    case TYPE_3:
        if (mXsca) {
            const atn::XSCameraAnimation* anim = mXsca->GetInstance(0);
            target = mCharaPosition;
            target += anim->GetTarget(0.0f) * atn::RotMatrixY(mCharaRotation.y);
            position = mCharaPosition;
            position += anim->GetPosition(0.0f) * atn::RotMatrixY(mCharaRotation.y);
        } else {
            target = atn::RenderManager::instance_->GetCamera().GetTarget();
            position = atn::RenderManager::instance_->GetCamera().GetPosition();
        }
        break;
    case TYPE_RESULT:
        target = atn::RenderManager::instance_->GetCamera().GetTarget();
        position = atn::RenderManager::instance_->GetCamera().GetPosition();
        mIsBirdView = Config::instance_->mLevelUpViewType == 1;
        break;
    case TYPE_RESULT_GROUP:
        target = atn::RenderManager::instance_->GetCamera().GetTarget();
        position = atn::RenderManager::instance_->GetCamera().GetPosition();
        mIsBirdView = Config::instance_->mLevelUpViewType == 1;
        break;
    }
    mMoveFrame = frame;
    mMoveRestFrame = frame;
    mStartPosition = position;
    mStartTarget = target;
    mCamera.SetTarget(target);
    mCamera.SetPosition(position);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    mFrame = 0;
    mUnk364 = 0;
    if (mIsBirdView) {
        mGameCamera->SaveMode(mBackupMode);
        mGameCamera->SetMode(GameCamera::MODE_BIRD_VIEW);
        mGameCamera->SetBirdViewTarget(target, (float)M_PI, 1);
    }
    mIsBirdViewRotationSet = 0;
    mRewindRate = 1.0f;
    mCharaInfoIndex = 0;
    mIsMessageStarted = 0;
    mMotionChara = 0;
}

// 0x80378CAC
void GameActionCamera::SaveCameraMode() {
    if (mIsBirdView) {
        mGameCamera->SaveMode(mBackupMode);
    }
}

// 0x80378CCC
void GameActionCamera::Stop() {
    mIsRunning = 0;
    SetAnimations(0, 0);
    mDistanceOffset = 0.0f;
    mMinFrame = 0.0f;
    if (mIsBirdView) {
        mGameCamera->LoadMode(mBackupMode);
        mIsBirdView = 0;
    }
}

// 0x80378D34, name descriptive: moves the position so that nothing is between it and the target.
static void AvoidWall(atn::Vector3& position, const atn::Vector3& target, const atn::Vector3& lastPosition,
                      int smooth) {
    atn::ColliResult entry;
    atn::Vector3 start = target;
    atn::Vector3 end = position;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mContact + entry.mNormal;
    }
    float step = (target - position).GetLength() / 4.0f;
    atn::Vector3 current = target;
    atn::Vector3 next;
    atn::Vector3 move;
    atn::Vector3 zero;
    int count = 0;
    for (int i = 1; i <= 4; i++) {
        move = (position - current).GetNormalize() * step;
        next = current + move;
        zero = atn::Vector3(0.0f, 0.0f, 0.0f);
        if (atn::ColliList::instance_->FindSphereHit(&entry, next, atn::Vector3(0.0f, 0.0f, 0.0f), 3.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            current.x = entry.mPosition.x;
            current.y = (next.y + entry.mPosition.y) / 2.0f;
            current.z = entry.mPosition.z;
            count++;
        } else {
            current = next;
        }
    }
    position = current;
    if (count > 0 && smooth) {
        if ((position - lastPosition).GetSquareLength() > 0.00001f) {
            position = atn::Lerp(lastPosition, position, 0.25f);
        }
    }
}

// 0x80379104, name descriptive: turns the animation in steps of 45 degrees until the
// camera sees the position; returns the angle.
static float FindVisibleAngle(const atn::XSCameraAnimation* anim, const atn::Vector3& position, float frame,
                              float rotationY) {
    atn::ColliResult entry;
    float angle;
    for (unsigned int i = 0; i < 8; i++) {
        atn::Vector3 target;
        atn::Vector3 camera;
        target = position;
        camera = position;
        angle = (float)M_PI * i / 4.0f;
        camera += anim->GetPosition(frame) * atn::RotMatrixY(rotationY + angle);
        atn::Vector3 start;
        atn::Vector3 end;
        start = target;
        end = camera;
        if (!atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                       atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                       atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            break;
        }
    }
    return angle;
}

// Inlined in GameActionCamera::Update; the name is descriptive.
inline const atn::Vector3& GameActionCamera::GetPosition() const {
    return mChara ? mChara->GetPosition() : mCharaPosition;
}

// 0x803792F0
void GameActionCamera::Update() {
    if (!mIsRunning) {
        return;
    }
    atn::Vector3 position;
    atn::Vector3 target;
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    float angle = mAngleOfView;
    if (mMoveRestFrame > 0) {
        if (mMoveRestFrame == mMoveFrame) {
            mMoveTarget = PlayerManager::instance_->GetCharaTop()->GetModel()->GetMatrix().GetTranslation();
            mMoveTarget.y += mOffsetY;
            mStartTarget = mChara->GetModel()->GetMatrix().GetTranslation();
            mStartTarget.y += mOffsetY;
            atn::Vector3 direction = mStartPosition - mStartTarget;
            atn::DirectionToRotation(direction);
            mMovePosition.Set(0.0f, 0.0f, mLength);
            mMovePosition.Transform(
                atn::RotMatrixY(0.1f * (float)M_PI + (0.2f * (float)M_PI * RANDOM_RATE() + direction.y)));
            mMovePosition += mMoveTarget;
            if (!mIsBirdViewRotationSet) {
                direction.Set(0.0f, 0.0f, 1.0f);
                atn::Matrix3x4 matrix = atn::GetRotationMatrix(mChara->GetModel()->GetMatrix());
                direction.Transform(matrix);
                float rotation = 0.0f;
                direction.y = 0.0f;
                if (fabsf(direction.x) > fabsf(direction.z)) {
                    rotation = (float)M_PI / 2.0f * (direction.x >= 0.0f ? -1.0f : 1.0f);
                } else if (direction.z < 0.0f) {
                    rotation = (float)M_PI;
                }
                rotation -= 0.2f * (float)M_PI;
                mBirdViewRotation = rotation;
                mGameCamera->SetBirdViewTarget(mGameCamera->mBirdViewTarget, rotation, 1);
                mIsBirdViewRotationSet = 1;
            }
        }
        target = mChara->GetModel()->GetMatrix().GetTranslation();
        target.y += mOffsetY;
        float rate =
            0.5f * sinf(0.5f * ((float)M_PI * (2.0f * ((float)(mMoveFrame - mMoveRestFrame) / mMoveFrame) - 1.0f))) +
            0.5f;
        position = atn::Lerp(mMovePosition, mStartPosition, rate);
        target = atn::Lerp(mMoveTarget, target, rate);
        mGameCamera->SetBirdViewTarget(mGameCamera->mBirdViewTarget,
                                       mBirdViewRotation + 0.2f * (float)M_PI * (1.0f - mRewindRate), 1);
        mMoveRestFrame--;
    } else {
        switch (mType) {
        case TYPE_HIT:
            if (mFrame < 20) {
                target = mChara->GetModel()->GetMatrix().GetTranslation();
                target.y += mOffsetY;
                position = mCamera.GetPosition();
                mMoveTarget = target;
            } else if (mFrame < 50) {
                target = atn::Lerp(mMoveTarget, mTargetPosition, (mFrame - 20) / 30.0f);
                position = mCamera.GetPosition();
                atn::Vector3 direction = target - position;
                float length = direction.GetLength();
                if (length > 60.0f) {
                    direction.Normalize();
                    float distance = 0.5f * (60.0f + length);
                    position = target - direction * distance;
                }
            } else {
                target = mCamera.GetTarget();
                position = mCamera.GetPosition();
                if (mIsBirdView) {
                    return;
                }
            }
            mFrame++;
            break;
        case TYPE_CHARA:
            if (mFrame < 160) {
                target = mChara->GetModel()->GetMatrix().GetTranslation();
                target.y += mOffsetY;
                float stickX = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
                float stickY = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
                position = mCamera.GetPosition();
                atn::Vector3 direction = target - position;
                float length = direction.GetLength();
                direction.Normalize();
                atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
                float speedX = fabsf(stickX);
                if (speedX > 0.4f) {
                    speedX *= 0.2f;
                    speedX *= speedX;
                    rotation.y += stickX > 0.0f ? speedX : -speedX;
                }
                float speedY = fabsf(stickY);
                if (speedY > 0.4f) {
                    speedY *= 0.2f;
                    speedY *= speedY;
                    rotation.x += stickY > 0.0f ? speedY : -speedY;
                }
                direction.Set(0.0f, 0.0f, 1.0f);
                direction.Transform(atn::EulerMatrix(rotation));
                position = direction * -length + target;
            } else if (mIsBirdView) {
                return;
            }
            mFrame++;
            break;
        case TYPE_2:
            if (mXsca) {
                atn::Vector3 lastPosition = mCamera.GetPosition();
                const atn::XSCameraAnimation* anim = mXsca->GetInstance(0);
                float frame = mFrame > anim->GetEndFrame() ? anim->GetEndFrame() : mFrame;
                float rotationY = mCheckCollision ? FindVisibleAngle(anim, mCharaPosition, 5.0f, mCharaRotation.y)
                                                  : 0.0f;
                target = mCharaPosition;
                position = mCharaPosition;
                target += anim->GetTarget(frame) * atn::RotMatrixY(mCharaRotation.y + rotationY);
                position += anim->GetPosition(frame) * atn::RotMatrixY(mCharaRotation.y + rotationY);
                if (anim->IsAnimation(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW)) {
                    angle = atn::math::DegreeToRadian(
                        anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, frame));
                    float aspectRate = mCamera.mAspectRate;
                    angle = 2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate);
                }
                if (frame > 50.0f && mChara->mSkill && mChara->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                    float rate = MIN(1.0f, (frame - 50.0f) / 4.0f);
                    angle *= atn::Lerp(1.0f, 0.3f, rate);
                    position.y += 2.0f * rate;
                    target.y += 2.5f * rate;
                    atn::RenderConfig::instance_->SetFrameStep(0.5f);
                }
                AvoidWall(position, mCharaPosition + atn::Vector3(0.0f, 5.0f, 0.0f), lastPosition, mFrame > 0);
                up.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(anim->GetRotation(frame).z)));
                if ((mNextXsca && mFrame > anim->GetEndFrame() - 30.0f) ||
                    (!mNextXsca && mFrame > anim->GetEndFrame())) {
                    if (mChara->mSkill && mChara->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                        atn::RenderConfig::instance_->SetFrameStep(1.0f);
                    }
                    if (mNextXsca) {
                        mXsca = 0;
                        mFrame = -1;
                    } else {
                        Stop();
                    }
                }
            } else if (mNextXsca) {
                atn::Vector3 lastPosition = mCamera.GetPosition();
                const atn::XSCameraAnimation* anim = mNextXsca->GetInstance(0);
                float frame = mFrame > anim->GetEndFrame() ? anim->GetEndFrame() : mFrame;
                float rotationY = FindVisibleAngle(anim, mTargetPosition + atn::Vector3(0.0f, 5.0f, 0.0f), 5.0f,
                                                   (float)M_PI + mCharaRotation.y);
                float scale = 1.5f * sinf(0.5f * rotationY);
                if (mChara->mSkill && mChara->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                    frame = MIN(anim->GetEndFrame(), 0.6f * mFrame);
                }
                target = mTargetPosition;
                position = mTargetPosition;
                target += anim->GetTarget(frame) * atn::RotMatrixY(rotationY + ((float)M_PI + mCharaRotation.y));
                position += anim->GetPosition(frame) * atn::RotMatrixY(rotationY + ((float)M_PI + mCharaRotation.y));
                atn::Vector3 direction = target - position;
                direction.y = 0.0f;
                position -= direction * (mDistanceOffset + scale);
                if (anim->IsAnimation(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW)) {
                    angle = atn::math::DegreeToRadian(
                        anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, frame));
                    float aspectRate = mCamera.mAspectRate;
                    angle = 2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate);
                }
                if (mChara->mSkill && mChara->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                    angle *= 1.2f;
                }
                AvoidWall(position, mTargetPosition + atn::Vector3(0.0f, 5.0f, 0.0f), lastPosition, mFrame > 0);
                up.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(anim->GetRotation(frame).z)));
                up.Transform(atn::RotMatrixY((float)M_PI + mCharaRotation.y));
                if (mGameCamera->mShake.IsActive()) {
                    atn::Vector3 offset = mGameCamera->mShake.CalcOffset();
                    atn::Vector3 view = target - position;
                    if (!(atn::Abs(view.GetSquareLength()) < FLT_EPSILON)) {
                        view.Normalize();
                    }
                    offset.Transform(atn::RotMatrixY(atn::GetRotationFromDirection(view).y));
                    target += offset;
                }
                if (mChara->mSkill && mChara->mSkill->mId == db::SKILL_ID_BIG_BANG) {
                    if (0.6f * mFrame > anim->GetEndFrame() && mFrame > mMinFrame) {
                        Stop();
                    }
                } else if (mFrame > anim->GetEndFrame() && mFrame > mMinFrame) {
                    Stop();
                }
            }
            mFrame++;
            break;
        case TYPE_3:
            if (mXsca) {
                atn::Vector3 lastPosition = mCamera.GetPosition();
                const atn::XSCameraAnimation* anim = mXsca->GetInstance(0);
                float rotationY;
                float frame = mFrame > anim->GetEndFrame() ? anim->GetEndFrame() : mFrame;
                if (frame >= 61.0f) {
                    const atn::Vector3& start = GetPosition();
                    rotationY = FindVisibleAngle(anim, start, anim->GetEndFrame(), mCharaRotation.y);
                } else {
                    rotationY = FindVisibleAngle(anim, GetPosition(), 5.0f, mCharaRotation.y);
                }
                target = GetPosition();
                position = GetPosition();
                target += anim->GetTarget(frame) * atn::RotMatrixY(mCharaRotation.y + rotationY);
                position += anim->GetPosition(frame) * atn::RotMatrixY(mCharaRotation.y + rotationY);
                if (frame >= 61.0f) {
                    atn::Vector3 direction = target - position;
                    direction.y = 0.0f;
                    position -= direction * mDistanceOffset;
                }
                if (anim->IsAnimation(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW)) {
                    angle = atn::math::DegreeToRadian(
                        anim->GetKeyAnim(atn::XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW, frame));
                    float aspectRate = mCamera.mAspectRate;
                    angle = 2.0f * (float)atan((float)tan(0.5f * angle) / aspectRate);
                }
                if (frame < 61.0f && frame > 50.0f) {
                    float rate = MIN(1.0f, (frame - 50.0f) / 5.0f);
                    angle *= atn::Lerp(1.0f, 0.3f, rate);
                }
                AvoidWall(position, GetPosition() + atn::Vector3(0.0f, 5.0f, 0.0f), lastPosition, mFrame > 0);
                up.Transform(atn::RotMatrixZ(atn::math::DegreeToRadian(anim->GetRotation(frame).z)));
                if (mFrame > anim->GetEndFrame()) {
                    Stop();
                }
            }
            mFrame++;
            break;
        case TYPE_RESULT: {
            int started = mIsMessageStarted;
            atn::Vector3 lastPosition = mCamera.GetPosition();
            int endFrame = mCharaInfos[mCharaInfoIndex].mSkillNum * 30 + 120;
            atn::Vector3 charaPosition = mCharaInfos[mCharaInfoIndex].mPosition;
            atn::Vector3 charaRotation = mCharaInfos[mCharaInfoIndex].mRotation;
            const atn::XSCameraAnimation* anim = mXsca->GetInstance(0);
            float frame = anim->GetEndFrame();
            float time = mCharaInfos[mCharaInfoIndex].mSkillNum > 0 ? 0.7f * mFrame : mFrame;
            frame = time > frame ? frame : time;
            target = charaPosition;
            target += anim->GetTarget(frame) * atn::RotMatrixY(charaRotation.y);
            position = charaPosition;
            position += anim->GetPosition(frame) * atn::RotMatrixY(charaRotation.y);
            // BUG: the angle is in degrees.
            up.Transform(atn::RotMatrixZ(anim->GetRotation(frame).z));
            atn::Vector3 side = target - position;
            side.y = 0.0f;
            side = side.GetNormalize().Cross(up);
            AvoidWall(position, charaPosition, lastPosition, mFrame > 0);
            if (mFrame < 3) {
                float rate = (3 - mFrame) / 3.0f;
                target -= side * rate * rate * 6.0f;
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = 1;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
            } else if (mFrame > endFrame - 5) {
                float rate = (mFrame - (endFrame - 5)) / 5.0f;
                target += side * rate * rate * 10.0f;
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = 1;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
            } else {
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = 0;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
                if (!mIsMessageStarted) {
                    mIsMessageStarted = 1;
                    GameUI::Order()->StartLevelUp(mChara);
                }
            }
            mMotionChara = mChara;
            atn::Model* model = mMotionChara->GetModel();
            if (model->GetMotionFrame(0) >= model->GetMotionEndFrame(0)) {
                if (MP::Manager2::instance_) {
                    mMotionChara->GetModel()->SetMotion(0, mMotionChara->GetBaseMotions(CharaTask::BASE_MOTION_WAIT),
                                                        0.0f, 1, 0, 0.1f, 1);
                } else if (mMotionChara->GetParam()->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                    mMotionChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTT00, 1.0f, 1, 0, 0.1f, 1);
                } else if (mMotionChara->GetCharaId() == db::CHARA_ID_ELZA) {
                    mMotionChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTS00_02, 1.0f, 1, 0, 0.1f, 1);
                } else {
                    mMotionChara->GetModel()->SetMotion(0, MOTION_ID::CH_WTS00, 1.0f, 1, 0, 0.1f, 1);
                }
            }
            mMotionChara->mMotionCommand.Update();
            mMotionChara->GetModel()->SetMotionSpeed(0, 1.0f);
            mMotionChara->GetModel()->UpdateMotion(1);
            mMotionChara->GetModel()->CalcMatrixStack(0);
            mMotionChara->UpdateEquipModels(10.0f);
            if (!started && mIsMessageStarted && GameVoice::instance_) {
                GameVoice::instance_->PlayBattleVoice(mMotionChara, db::VoiceTable::VOICE_LEVEL_UP_1, 15, 1.0f, 10.0f);
            }
            if (mFrame > endFrame) {
                mCharaInfoIndex++;
                if (mCharaInfoIndex >= (int)mCharaInfos.size()) {
                    Stop();
                } else {
                    mFrame = 0;
                    mChara = mCharaInfos[mCharaInfoIndex].mChara;
                    mIsMessageStarted = 0;
                }
            } else {
                mFrame++;
                if (mFrame >= 3 && mFrame < endFrame - 5 && mCharaInfos[mCharaInfoIndex].mSkillNum <= 0 &&
                    Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) && !MP::Manager2::instance_) {
                    mFrame = endFrame - 5;
                }
                if (GameUI::Order()->HasNewSkill()) {
                    if (mFrame == endFrame - 5) {
                        if (GameUI::Order()->HasNewSkill()) {
                            if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) ||
                                MP::Manager2::instance_) {
                                mFrame = endFrame - 5;
                            } else {
                                mFrame = endFrame - 6;
                                GameUI::Order()->mIsResultKept = 1;
                                MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKIP_RESULT,
                                                                         atn::Vector3(atn::constant::VEC3_ZERO), 0);
                            }
                        }
                    } else if (mFrame < endFrame - 5) {
                        GameUI::Order()->mIsResultKept = 1;
                    }
                }
            }
            break;
        }
        case TYPE_RESULT_GROUP: {
            int started = mIsMessageStarted;
            atn::Vector3 charaPosition = mCharaInfos[mCharaInfoIndex].mPosition;
            atn::Vector3 charaRotation = mCharaInfos[mCharaInfoIndex].mRotation;
            const atn::XSCameraAnimation* anim = mXsca->GetInstance(0);
            float frame = 0.6f * mFrame;
            frame = frame > anim->GetEndFrame() ? anim->GetEndFrame() : frame;
            target = charaPosition;
            target += anim->GetTarget(frame) * atn::RotMatrixY(charaRotation.y);
            position = charaPosition;
            position += anim->GetPosition(frame) * atn::RotMatrixY(charaRotation.y);
            // BUG: the angle is in degrees.
            up.Transform(atn::RotMatrixZ(anim->GetRotation(frame).z));
            atn::Vector3 side = target - position;
            side.y = 0.0f;
            side = side.GetNormalize().Cross(up);
            if (mFrame < 3) {
                float rate = (3 - mFrame) / 3.0f;
                target -= side * rate * rate * 6.0f;
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = 1;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
            } else if (mFrame > 40) {
                float rate = MIN(1.0f, (mFrame - 40) / 15.0f);
                float ease = 0.5f * (1.0f + sinf((float)M_PI * rate - (float)M_PI / 2.0f));
                side = position - target;
                side.Normalize();
                side.y = -side.y;
                position += side * 30.0f * ease;
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = ease < 0.9f;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
            } else {
                atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
                blur.mEnabled = 0;
                atn::RenderConfig::instance_->SetMotionBlur(blur);
                if (!mIsMessageStarted) {
                    mIsMessageStarted = 1;
                    GameUI::Order()->StartLevelUp(mChara);
                }
            }
            for (unsigned int i = 0; i < mCharaInfos.size(); i++) {
                CharaTask* chara = mCharaInfos[i].mChara;
                if (chara->GetModel()->GetMotionFrame(0) >= chara->GetModel()->GetMotionEndFrame(0)) {
                    chara->GetModel()->SetMotion(0, chara->GetBaseMotions(CharaTask::BASE_MOTION_WAIT),
                                                 0.0f, 1, 0, 0.05f, 1);
                }
                chara->mMotionCommand.Update();
                chara->GetModel()->SetMotionSpeed(0, 1.0f);
                chara->GetModel()->UpdateMotion(1);
                chara->GetModel()->CalcMatrixStack(0);
                chara->UpdateEquipModels(10.0f);
                if (i == 0 && !started && mIsMessageStarted && GameVoice::instance_) {
                    GameVoice::instance_->PlayBattleVoice(chara, db::VoiceTable::VOICE_LEVEL_UP_1, 15, 1.0f, 10.0f);
                }
            }
            mFrame++;
            break;
        }
        }
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.SetUpVector(up);
    mCamera.CalcMatrix();
    if (mIsBirdView) {
        mGameCamera->SetBirdViewTarget(target, mGameCamera->mBirdViewRotationY, 1);
        mGameCamera->Update();
        atn::RenderManager::Order()->SetCamera(mGameCamera->GetCamera());
    } else {
        atn::RenderManager::Order()->SetCamera(mCamera);
    }
}

// 0x8037C690
void GameActionCamera::SetAnimations(atn::XSCAObject* xsca, atn::XSCAObject* nextXsca) {
    mXsca = xsca;
    mNextXsca = nextXsca;
}

// 0x8037C69C
void GameActionCamera::Draw() {
    if (mMotionChara) {
        mMotionChara->DrawRegister();
    }
    if (mType == TYPE_RESULT_GROUP) {
        for (unsigned int i = 0; i < mCharaInfos.size(); i++) {
            mCharaInfos[i].mChara->DrawRegister();
        }
    }
}
