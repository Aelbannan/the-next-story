#include "chr/ControlMoveCursor.h"

#include <macros.h>

#include "CharaTask.h"
#include "GameTask.h"
#include "atn/ColliBase.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"

namespace chr {

ControlMoveCursor::ControlMoveCursor(CharaTask* owner)
    : ControlBase(owner), mCursorPosition(owner->GetPosition()), mBasePosition(owner->GetPosition()),
      mCursorSpeed(0.0f), mMoveByCamera(false) {}

void ControlMoveCursor::MoveCursor(const RaisedArea* raisedArea, float minLength, float maxLength, float sectorAngle) {
    if (mMoveByCamera) {
        MoveCursorByCamera(raisedArea, minLength, maxLength, sectorAngle);
    } else {
        MoveCursorByStick(raisedArea, minLength, maxLength, sectorAngle);
    }
}

void ControlMoveCursor::MoveCursorByStick(const RaisedArea* raisedArea, float minLength, float maxLength,
                                          float sectorAngle) {
    atn::Vector3 stick;
    stick.x = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    stick.y = 0.0f;
    stick.z = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    float length = stick.GetLength();
    atn::Vector3 rotation(mOwner->GetRotation());
    if (length >= 0.4f) {
        float cameraAngle = atn::RenderManager::Order()->GetCamera().GetRotation().y;
        rotation = atn::GetRotationFromDirection(stick);
        rotation.y = cameraAngle - rotation.y;
        float rate = (length - 0.4f) / 0.6f;
        rate = MIN(1.0f, rate * rate);
        if (mCursorSpeed < 4.0f) {
            mCursorSpeed += 0.4f;
            if (mCursorSpeed > 4.0f) {
                mCursorSpeed = 4.0f;
            }
        }
        float speed = rate * mCursorSpeed;
        atn::Vector3 move(0.0f, 0.0f, speed);
        move.Transform(atn::RotMatrixY(rotation.y));
        atn::Vector3 offset = mCursorPosition + move;
        offset -= mBasePosition;
        if (offset.GetLength() > minLength) {
            mCursorPosition += move;
        } else {
            move = mCursorPosition + move - mBasePosition;
            move.y = 0.0f;
            move.Normalize();
            mCursorPosition = move * (0.00001f + minLength) + mBasePosition;
        }
        mCursorPosition.y = mBasePosition.y;
        if (raisedArea != 0 && (raisedArea->mPosition - mCursorPosition).GetLengthXZ() < raisedArea->mRadius) {
            mCursorPosition.y += raisedArea->mHeight;
        }
        move = mCursorPosition - mBasePosition;
        if (maxLength < move.GetLength()) {
            move.Normalize();
            mCursorPosition = mBasePosition + move * maxLength;
        }
        move = mCursorPosition - mBasePosition;
        float distance = move.GetLength();
        if (distance > 0.0f) {
            move.Normalize();
            atn::Vector3 direction = mOwner->GetDirection();
            if (sectorAngle < 0.0f) {
                direction = -direction;
            }
            float dot = direction.Dot(move);
            if (dot < atn::math::Cos(atn::Fabs(0.5f * sectorAngle))) {
                float moveAngle = atn::GetRotationFromDirection(move).y;
                float angle = atn::GetRotationFromDirection(direction).y;
                float difference = atn::NormalizeAngle(moveAngle - angle);
                if (difference > 0.0f) {
                    angle += atn::Fabs(0.5f * sectorAngle);
                    difference -= atn::Fabs(0.5f * sectorAngle);
                } else {
                    angle -= atn::Fabs(0.5f * sectorAngle);
                    difference += atn::Fabs(0.5f * sectorAngle);
                }
                move.Set(0.0f, 0.0f, distance * atn::math::Cos(difference));
                move.Transform(atn::RotMatrixY(angle));
                mCursorPosition = mBasePosition + move;
            }
        }
        atn::Vector3 ownerRotation(mOwner->GetRotation());
        ownerRotation.y = atn::GetRotationFromDirection(move).y;
        mOwner->SetRotation(ownerRotation);
    } else {
        mCursorSpeed = 0.0f;
    }
}

void ControlMoveCursor::MoveCursorByCamera(const RaisedArea* raisedArea, float minLength, float maxLength,
                                           float sectorAngle) {
    GameCamera& camera = GameTask::instance_->GetCamera();
    if (camera.GetMode() != GameCamera::MODE_CROUCH || camera.GetMode() != camera.GetPrevMode()) {
        return;
    }
    const atn::Camera& view = camera.mDrawCamera;
    atn::Vector3 direction = view.GetDirection();
    atn::Vector3 position = mOwner->GetNearestViewRayPoint();
    atn::ColliResult entry;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, position, position + direction * maxLength,
                                                      atn::ColliAttribute::FLAG_PASS_SHOT, mOwner->GetColliCapsule(),
                                                      0)) {
        mCursorPosition = entry.mContact;
    } else {
        mCursorPosition = position + direction * maxLength;
    }
    atn::Vector3 forward = camera.GetCamera().GetDirection();
    forward.y = 0.0f;
    mOwner->SetRotation(atn::GetRotationFromDirection(forward));
}

bool ControlMoveCursor::IsOverheadClear() const {
    atn::Vector3 start = mOwner->GetPosition();
    atn::Vector3 end = mOwner->GetPosition();
    start.y += 5.0f;
    end.y += 23.0f;
    return mOwner->IsWall(start, end) == 0;
}

}  // namespace chr
