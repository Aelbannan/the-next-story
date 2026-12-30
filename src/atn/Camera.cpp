#include "atn/Camera.h"

#include "atn/MatrixUtil.h"
#include "atn/Pad.h"

#include <float.h>
#include <math.h>
#include <revolution/MTX.h>

namespace atn {

Camera::Camera(CAM_TYPE type, CAM_PROJECTION projection)
    : mType(type),
      mProjection(projection),
      mPosition(1.0f, 1.0f, 1.0f),
      mTarget(0.0f, 0.0f, 0.0f),
      mUpVector(0.0f, 1.0f, 0.0f),
      mRotation((float)M_PI / 4.0f, (float)M_PI / 4.0f, 0.0f),
      mRoll(0.0f),
      mTop(1.0f),
      mBottom(-1.0f),
      mLeft(-1.0f),
      mRight(1.0f),
      mLength(1.0f),
      mAngleOfView((float)M_PI / 6.0f),
      mAspectRate(1.0f),
      mNearClip(1.0f),
      mFarClip(10000.0f) {
    CalcMatrix();
}

Camera::~Camera() {}

void Camera::CalcMatrix() {
    switch (mType) {
        case CAM_TYPE_LOOK_AT: {
            if (fabsf((mPosition - mTarget).GetSquareLength()) < FLT_EPSILON) {
                mTarget.z += 0.1f;
            }
            mViewMtx.SetLookAt(mPosition, mTarget, mUpVector);
            mRotation = -GetDirection();
            DirectionToRotation(mRotation);
            mLength = (mTarget - mPosition).GetLength();
            break;
        }
        case CAM_TYPE_ROLL: {
            Vector3 back = mPosition - mTarget;
            mViewMtx.SetIdentity();
            if (0.0f == back.x && 0.0f == back.z) {
                Vector3 right(1.0f, 0.0f, 0.0f);
                Vector3 move(-mPosition.x, -mPosition.z, -mPosition.y);
                Vector3 up(0.0f, 0.0f, 1.0f);
                Vector3 look(0.0f, 1.0f, 0.0f);
                if (back.y <= 0.0f) {
                    look.y *= -1.0f;
                    move.y *= -1.0f;
                } else {
                    up.z *= -1.0f;
                    move.z *= -1.0f;
                }
                mViewMtx.SetTranslation(move.x, move.y, move.z);
                SetRow(mViewMtx, 0, right);
                SetRow(mViewMtx, 1, up);
                // BUG: look was meant, back does not have the length 1.
                SetRow(mViewMtx, 2, back);
            } else {
                Vector3 side(back.z, 0.0f, -back.x);
                back.Normalize();
                side.Normalize();
                Vector3 up;
                up = back.Cross(side);
                float c = cosf(mRoll);
                float s = sinf(mRoll);
                Vector3 newSide;
                newSide.x = s * up.x + c * side.x;
                newSide.y = s * up.y;
                newSide.z = s * up.z + c * side.z;
                Vector3 newUp;
                newUp.x = c * up.x - s * side.x;
                newUp.y = c * up.y;
                newUp.z = c * up.z - s * side.z;
                mViewMtx.SetTranslation(-mPosition.Dot(newSide), -mPosition.Dot(newUp),
                                        -mPosition.Dot(back));
                SetRow(mViewMtx, 0, newSide);
                SetRow(mViewMtx, 1, newUp);
                SetRow(mViewMtx, 2, back);
            }
            break;
        }
        case CAM_TYPE_ROTATION: {
            mViewMtx = TransMatrix(mPosition);
            mViewMtx.PreMultiply(EulerMatrix(mRotation));
            mUpVector.Set(0.0f, 1.0f, 0.0f);
            Matrix3x4 matrix = RotMatrix('z', mRotation.z);
            mUpVector.Transform(matrix);
            mTarget.Set(0.0f, 0.0f, mLength);
            matrix = RotMatrixZXY(mRotation.x, mRotation.y, 0.0f);
            mTarget.Transform(matrix);
            break;
        }
    }

    switch (mProjection) {
        case CAM_PROJECTION_PERSPECTIVE:
            mProjectionMtx.SetPerspective(mAngleOfView, mAspectRate, mNearClip, mFarClip);
            break;
        case CAM_PROJECTION_ORTHO:
            mProjectionMtx.SetOrtho(mTop, mBottom, mLeft, mRight, mNearClip, mFarClip);
            break;
    }

    mInverseViewMtx = GetInverse(mViewMtx);

    switch (mProjection) {
        case CAM_PROJECTION_PERSPECTIVE:
            mFrustum.SetPerspective(mViewMtx, mAngleOfView, mAspectRate, mNearClip, mFarClip);
            break;
        case CAM_PROJECTION_ORTHO:
            mFrustum.Set(mViewMtx, 1, mTop, mBottom, mLeft, mRight, mNearClip, mFarClip, 1.0f);
            break;
    }
}

void Camera::ChangeFarClip(float farClip) {
    mFarClip = farClip;
    switch (mProjection) {
        case CAM_PROJECTION_PERSPECTIVE:
            mProjectionMtx.SetPerspective(mAngleOfView, mAspectRate, mNearClip, mFarClip);
            mFrustum.SetPerspective(mViewMtx, mAngleOfView, mAspectRate, mNearClip, mFarClip);
            break;
        case CAM_PROJECTION_ORTHO:
            mProjectionMtx.SetOrtho(mTop, mBottom, mLeft, mRight, mNearClip, mFarClip);
            mFrustum.Set(mViewMtx, 1, mTop, mBottom, mLeft, mRight, mNearClip, mFarClip, 1.0f);
            break;
    }
}

int Camera::PadControl(float moveSpeed, float rotateSpeed) {
    int moved = 0;
    const Vector3& up = mUpVector;
    Vector3 position = mPosition;
    Vector3 target = mTarget;
    Vector3 direction = GetDirection();
    Vector3 side = direction.Cross(up);
    if (side.GetSquareLength() < 0.01f) {
        side.Set(0.0f, 0.0f, 1.0f);
    }

    Pad::Key upKey = Pad::KEY_CL_ZL;
    Pad::Key downKey = Pad::KEY_CL_ZR;
    if (Pad::instance_->IsClassicController(Pad::PORT_0) == 0) {
        upKey = Pad::KEY_ONE;
        downKey = Pad::KEY_TWO;
    } else if (Pad::instance_->IsOldVersionClassicController(Pad::PORT_0) != 0) {
        upKey = Pad::KEY_CL_L;
        downKey = Pad::KEY_CL_R;
    }

    if (Pad::instance_->On(Pad::PORT_0, upKey) && Pad::instance_->On(Pad::PORT_0, downKey)) {
        float value = Pad::instance_->Analog(Pad::PORT_0, Pad::ANALOG_STICK_LEFT_Y, 1);
        if (fabsf(value) > 0.1f) {
            moved = 1;
            position += direction * value * moveSpeed;
        }
    } else {
        float value = Pad::instance_->Analog(Pad::PORT_0, Pad::ANALOG_STICK_LEFT_X, 1);
        if (fabsf(value) > 0.1f) {
            moved = 1;
            position += side * value * moveSpeed;
            target += side * value * moveSpeed;
        }
        value = Pad::instance_->Analog(Pad::PORT_0, Pad::ANALOG_STICK_LEFT_Y, 1);
        if (fabsf(value) > 0.1f) {
            moved = 1;
            position += direction * value * moveSpeed;
            target += direction * value * moveSpeed;
        }
        value = Pad::instance_->GetPressure(Pad::PORT_0, upKey);
        value -= Pad::instance_->GetPressure(Pad::PORT_0, downKey);
        if (fabsf(value) > 0.1f) {
            moved = 1;
            position.y += moveSpeed * value;
            target.y += moveSpeed * value;
        }
    }

    Vector3 rotation = GetRotationFromDirection(direction);

    float value = Pad::instance_->Analog(Pad::PORT_0, Pad::ANALOG_STICK_RIGHT_X, 1);
    if (fabsf(value) > 0.1f) {
        Matrix3x4 matrix = RotMatrix(up, 0.05f * -value * rotateSpeed / 3.0f);
        target = (target - position) * matrix + position;
        moved = 1;
    }
    value = Pad::instance_->Analog(Pad::PORT_0, Pad::ANALOG_STICK_RIGHT_Y, 1);
    if (fabsf(value) > 0.1f) {
        Matrix3x4 matrix = RotMatrix(side, 0.05f * value * rotateSpeed / 3.0f);
        target = (target - position) * matrix + position;
        moved = 1;
    }

    Vector3 front = target - position;
    front.y = 0.0f;
    if (front.GetSquareLength() < 0.01f) {
        front.Set(0.0f, 0.0f, 1.0f);
    } else {
        front.Normalize();
    }

    Vector3 move(0.0f, 0.0f, 0.0f);
    if (Pad::instance_->On(Pad::PORT_0, Pad::KEY_UP)) {
        move += front * moveSpeed;
    }
    if (Pad::instance_->On(Pad::PORT_0, Pad::KEY_DOWN)) {
        move -= front * moveSpeed;
    }
    if (Pad::instance_->On(Pad::PORT_0, Pad::KEY_RIGHT)) {
        move += front.Cross(Vector3(0.0f, 1.0f, 0.0f)) * moveSpeed;
    }
    if (Pad::instance_->On(Pad::PORT_0, Pad::KEY_LEFT)) {
        move -= front.Cross(Vector3(0.0f, 1.0f, 0.0f)) * moveSpeed;
    }
    position += move;
    target += move;

    mPosition = position;
    mTarget = target;
    CalcMatrix();
    return moved;
}

}  // namespace atn
