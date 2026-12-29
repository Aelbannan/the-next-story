#include "Event/Camera.h"

#include <float.h>
#include <macros.h>
#include <math.h>

#include "Config.h"
#include "Event/Actor.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "Random.h"
#include "SetConfig.h"
#include "atn/Model.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelBase.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SoundManager.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"

namespace Event {

// One of the steps from a value to another one that are left. The names are descriptive.
template <typename T>
static inline T Step(const T& from, const T& to, float count) {
    if (count <= 0.0f) {
        return to;
    }
    return from + (to - from) / count;
}

// The names of the next two are descriptive too.
static inline float GetSquareDistanceXZ(const atn::Vector3& a, const atn::Vector3& b) {
    float x = a.x - b.x;
    float z = a.z - b.z;
    return x * x + z * z;
}

static inline float GetDistanceXZ(const atn::Vector3& a, const atn::Vector3& b) {
    return sqrt(GetSquareDistanceXZ(a, b));
}

// 0x80112220, name descriptive: splits a value into its amount and its sign.
void SplitSign(const float& value, float& amount, float& sign) {
    sign = value > 0.0f ? 1.0f : -1.0f;
    amount = fabsf(value);
}

// 0x80112254
Camera::Camera() : mBaseDirection(0.0f, 0.0f, 1.0f), mPositionPath(0, "", 0), mTargetPath(0, "", 0) {
    mGameBlendTime = 0.0f;
    mGameBlendFrames = -1.0f;
    mNewPosition = atn::constant::VEC3_ZERO;
    mNewTarget = atn::constant::VEC3_ZERO;
    mRotation = atn::constant::VEC3_ZERO;
    mRotationLimit = atn::constant::VEC3_ZERO;
    mNewRoll = 0.0f;
    mMode = MODE_GAMEPLAY;
    mFlag.mAll = 0;
    mTransition.mType = Transition::TYPE_NONE;
    mTransition.mFrames = 0;
    mNextTransition.mType = Transition::TYPE_NONE;
    mNextTransition.mFrames = 0;
    mInterpolationTime = 0.0f;
    mShake.mTime = -1.0f;
    mShake.mUnk38 = atn::constant::VEC3_ZERO;
    mFov = atn::math::DegreeToRadian(60.0f);
    mControlSpeed = 0.05f;
    SetPosition(200.0f, 200.0f, 200.0f);
    SetTarget(0.0f, 0.0f, 0.0f);
    ResetSetting();
    mInterpolationCurve = -1;
    mPathCurve = -1;
    mApHead = 0;
}

// 0x80112784
void Camera::Reset() {
    mMode = MODE_GAMEPLAY;
    ResetSetting();
    mAmbient.mFile = 0;
    mAmbient.mSpeed = 1.0f;
    mAmbient.mPositionScale = 1.0f;
    mAmbient.mRotationScale = 1.0f;
    mAmbient.mFrame = 0.0f;
    mAmbient.mIsAbsolute = 0;
    mShake.mTime = -1.0f;
    mFlag.mHasInertia = 0;
}

// 0x80112840
void Camera::ResetSetting() {
    if (atn::GraphicsDevice::instance_ != 0) {
        SetAspectRate(atn::GraphicsDevice::instance_->GetAspect());
    }
    if (atn::RenderConfig::instance_ != 0) {
        SetNearClip(atn::RenderConfig::instance_->mCameraNearClip);
        SetFarClip(atn::RenderConfig::instance_->mCameraFarClip);
    }
    SetAngleOfView(mFov);
    mLookAround.x = mLookAround.y = mLookAround.z = 0.0f;
    mUnk650.x = mUnk650.y = mUnk650.z = 0.0f;
}

// 0x801128C4
void Camera::StartTransition(int reset) {
    mInterpolationTime = 0.0f;
    mTransition.mType = mNextTransition.mType;
    mTransition.mFrames = mNextTransition.mFrames;
    mNextTransition.mType = Transition::TYPE_NONE;
    mNextTransition.mFrames = 0;
    mFlag.mIsImmediate = 0;
    if (reset) {
        mRotation = atn::constant::VEC3_ZERO;
    }
}

// 0x80112918
void Camera::SetTransition(int type, int frames, int curve) {
    mNextTransition.mType = type;
    mNextTransition.mFrames = frames;
    mInterpolationCurve = Manager::s_Instance->AddTransCurve(curve);
}

// Inlined in Event::Camera::UpdatePosition. It stands here because the game has GetTarget and SetTarget of atn::Camera
// at this place (0x80112958, 0x80112960).
void Camera::FollowTarget(const atn::Vector3& target) {
    if (mFlag.mHasInertia == 1) {
        atn::Vector3 from = GetTarget();
        atn::Vector3 to = target;
        atn::Vector3 direction = to - from;
        float length = direction.GetLength();
        direction.Normalize();
        direction *= length * mAccel;
        SetTarget(from + direction);
    } else {
        SetTarget(target);
    }
}

// 0x80112974
void Camera::SetInertia(float accel, float decel, int enable) {
    mFlag.mHasInertia = enable != 0;
    mUnk3A4 = atn::constant::VEC3_ZERO;
    mAccel = accel;
    mDecel = decel;
}

// 0x801129B4
void Camera::SetGameplayMode() {
    mMode = MODE_GAMEPLAY;
}

// 0x801129C0
void Camera::SetPathRate(float rate) {
    mPathRate = MAX(0.0f, MIN(1.0f, rate));
}

// 0x80112A00
atn::Vector3 Camera::Localisation::GetPosition(float rate) const {
    if (mPath != 0) {
        return mPath->GetPosition(rate);
    }
    const atn::Model* model = mActor->GetModel();
    const atn::Matrix3x4* matrix = model != 0 ? model->GetNodeMatrixByCrc(mNodeId) : 0;
    atn::Vector3 position;
    if (matrix != 0) {
        position = atn::GetTranslation(*matrix);
    } else {
        position = mActor->GetPosition();
    }
    atn::Vector3 offset = mOffset;
    offset.Transform(atn::RotMatrix('y', mActor->GetRotation().y));
    return position + offset;
}

// 0x80112B64
// BUG: the path is a copy, so mPositionPath and mTargetPath never change.
void Camera::AddPathPoint(atn::Vector3 position, Path path, int keep) {
    Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    if (!keep) {
        int count = path.mPoints.size();
        for (int i = 0; i < count; i++) {
            path.RemovePoint(&path.mPoints[0]);
        }
    }
    path.mOwner = sequence;
    Point point;
    point.mPosition = position;
    point.mRotY = 0.0f;
    path.AddPoint(point);
    if ((int)path.mPoints.size() > 2) {
        path.RemovePoint(&path.mPoints[0]);
    }
}

// 0x80112F5C
void Camera::SetTargetMode(const Localisation& position, const Localisation& target, int reset, int keep, int curve,
                           float roll) {
    StartTransition(reset);
    mPathCurve = Manager::GetInstance()->AddMoveCurve(curve);
    mMode = MODE_TARGET;
    mPositionLocalisation = position;
    mTargetLocalisation = target;
    AddPathPoint(mPositionLocalisation.GetPosition(0.0f), mPositionPath, keep);
    AddPathPoint(mTargetLocalisation.GetPosition(0.0f), mTargetPath, keep);
    mPathRate = 0.0f;
    float rate = Manager::GetInstance()->GetMoveCurveValue(mPathCurve, mPathRate);
    mNewPosition = mPositionLocalisation.GetPosition(rate);
    mNewTarget = mTargetLocalisation.GetPosition(rate);
    mNewRoll = roll;
    mLastTarget = GetTarget();
    if (Manager::GetInstance()->IsSkipping()) {
        Update(0);
    }
}

// 0x8011375C
void Camera::SetFirstPersonMode(const Localisation& position, int reset, float limitX, float limitY, float speed) {
    StartTransition(reset);
    mMode = MODE_FIRST_PERSON;
    mPositionLocalisation = position;
    mNewPosition = mPositionLocalisation.GetPosition(0.0f);
    if (limitX > atn::math::DegreeToRadian(89.0f)) {
        limitX = atn::math::DegreeToRadian(89.0f);
    }
    mRotationLimit = atn::Vector3(limitX, limitY, 0.0f);
    mControlSpeed = speed;
    if (Manager::s_Instance->IsSkipping()) {
        Update(0);
    }
}

// 0x801139E4
void Camera::SetZoomMode(const Localisation& target, int reset, float distance, float roll) {
    StartTransition(reset);
    mMode = MODE_ZOOM;
    mTargetLocalisation = target;
    mNewTarget = mTargetLocalisation.GetPosition(0.0f);
    mNewPosition = mNewTarget + (GetPosition() - mNewTarget).GetNormalize() * distance;
    mNewRoll = roll;
    if (Manager::s_Instance->IsSkipping()) {
        Update(0);
    }
}

// 0x80113CD4
void Camera::SetPathMode(const Localisation& position, const Localisation& target, int curve, int reset, float roll) {
    StartTransition(reset);
    mPathCurve = Manager::s_Instance->AddMoveCurve(curve);
    mMode = MODE_PATH;
    mPathRate = 0.0f;
    float rate = Manager::s_Instance->GetMoveCurveValue(mPathCurve, mPathRate);
    mPositionLocalisation = position;
    mNewPosition = mPositionLocalisation.GetPosition(rate);
    mTargetLocalisation = target;
    mNewTarget = mTargetLocalisation.GetPosition(rate);
    mNewRoll = roll;
    if (Manager::s_Instance->IsSkipping()) {
        Update(0);
    }
}

// 0x801140A0
void Camera::SetMovableMode(Path* path, const Localisation& target, int curve, int reset, float speed, float start,
                            float roll) {
    StartTransition(reset);
    mPathCurve = Manager::s_Instance->AddMoveCurve(curve);
    mMode = MODE_MOVABLE;
    mPathSpeed = speed;
    mPathRate = start;
    float rate = Manager::s_Instance->GetMoveCurveValue(mPathCurve, mPathRate);
    mPositionLocalisation.mPath = path;
    mNewPosition = mPositionLocalisation.GetPosition(rate);
    mTargetLocalisation = target;
    mNewTarget = mTargetLocalisation.GetPosition(rate);
    mNewRoll = roll;
    if (Manager::s_Instance->IsSkipping()) {
        Update(0);
    }
}

// 0x80114468
void Camera::EndFocus() {
    mFocus.mEnabled = 0;
    atn::RenderConfig::instance_->mDof.mEnabled = 0;
}

// 0x8011447C
void Camera::StartFocus(int frames, int clearFar, float farStart, float farEnd, float nearStart, float nearEnd,
                        float blurHeight, float blurWidth) {
    mFocus.mEnabled = 1;
    mFocus.mFarStart = farStart;
    mFocus.mFarEnd = farEnd;
    mFocus.mNearStart = nearStart;
    mFocus.mNearEnd = nearEnd;
    mFocus.mBlurHeight = blurHeight;
    mFocus.mBlurWidth = blurWidth;
    mFocus.mFrames = frames;
    mFocus.mClearFar = clearFar;
}

// 0x801144A8
void Camera::UpdateFocus() {
    if (atn::RenderConfig::instance_ != 0 && mFocus.mEnabled != 0) {
        float rate;
        if (mFocus.mFrames > 0) {
            rate = 1.0f / mFocus.mFrames--;
        } else {
            rate = 1.0f;
        }
        atn::RenderConfig::Dof& dof = atn::RenderConfig::instance_->mDof;
        float farStart = atn::Interpolate(dof.mStart, mFocus.mFarStart, rate);
        float farEnd = atn::Interpolate(dof.mEnd, mFocus.mFarEnd, rate);
        float nearStart = atn::Interpolate(dof.mNearStart, mFocus.mNearStart, rate);
        float nearEnd = atn::Interpolate(dof.mNearEnd, mFocus.mNearEnd, rate);
        float blurHeight = atn::Interpolate(dof.mBlurHeight, mFocus.mBlurHeight, rate);
        float blurWidth = atn::Interpolate(dof.mBlurWidth, mFocus.mBlurWidth, rate);
        float nearClip = GetNearClip();
        float farClip = GetFarClip();
        nearEnd = atn::Max(nearClip, atn::Min(farClip, nearEnd));
        nearStart = atn::Max(nearClip, atn::Min(farClip, nearStart));
        farStart = atn::Max(nearClip, atn::Min(farClip, farStart));
        farEnd = atn::Max(nearClip, atn::Min(farClip, farEnd));
        dof.mEnabled = 1;
        dof.mStart = farStart;
        dof.mEnd = farEnd;
        dof.mNearStart = nearStart;
        dof.mNearEnd = nearEnd;
        dof.mBlurHeight = blurHeight;
        dof.mBlurWidth = blurWidth;
        dof.mClearFar = mFocus.mClearFar;
    }
}

// 0x8011462C
void Camera::SetShake(int enable, const atn::Vector3& amplitude, const atn::Vector3& frequency, float amplitudeRandom,
                      float frequencyRandom) {
    if (enable) {
        mShake.mTime = 0.0f;
        mShake.mUnk38 = atn::constant::VEC3_ZERO;
        mShake.mCurrentAmplitude = mShake.mAmplitude = amplitude;
        mShake.mAmplitudeRandom = amplitudeRandom;
        mShake.mCurrentFrequency = mShake.mFrequency = frequency;
        mShake.mFrequencyRandom = frequencyRandom;
    } else {
        mShake.mTime = -1.0f;
    }
}

// 0x801146A4
void Camera::UpdateShake() {
    if (-1.0f == mShake.mTime) {
        return;
    }
    atn::Vector3 x;
    atn::Vector3 y;
    atn::Vector3 z;
    atn::Vector3 offset;
    atn::Vector3 position = mPosition;
    atn::Vector3 target = mTarget;
    for (int i = 0; i < 3; i++) {
        float range = mShake.mAmplitudeRandom * (0.5f * mShake.mAmplitude[i]);
        mShake.mCurrentAmplitude[i] += GetRandomFloat(-range, range);
        mShake.mCurrentAmplitude[i] = atn::Max(0.0f, atn::Min(mShake.mAmplitude[i], mShake.mCurrentAmplitude[i]));
        range = mShake.mFrequencyRandom * (0.5f * mShake.mFrequency[i]);
        mShake.mCurrentFrequency[i] += GetRandomFloat(-range, range);
        mShake.mCurrentFrequency[i] = atn::Max(0.0f, atn::Min(mShake.mFrequency[i], mShake.mCurrentFrequency[i]));
        float amplitude = mShake.mCurrentAmplitude[i];
        float frequency = mShake.mCurrentFrequency[i];
        offset[i] = amplitude * sinf(mShake.mTime * frequency * Manager::GetInstance()->GetFrameStep());
    }
    x = atn::GetRow(GetViewMtx(), 0) * offset.x;
    y = atn::GetRow(GetViewMtx(), 1) * offset.y;
    z = atn::GetRow(GetViewMtx(), 2) * offset.z;
    offset = x + y + z;
    SetPosition(position + offset);
    SetTarget(target + offset);
    mShake.mTime += 1.0;
}

// 0x80114AB4
void Camera::UpdateMotion() {
    if (mAmbient.mFile != 0 && 0.0f != Manager::GetInstance()->GetFrameStep()) {
        float positionScale = mAmbient.mPositionScale;
        float rotationScale = mAmbient.mRotationScale;
        if (mAmbient.mBlendFrames > 0.0f) {
            float rate = mAmbient.mBlendTime / mAmbient.mBlendFrames;
            positionScale *= rate;
            rotationScale *= rate;
        } else if (mAmbient.mBlendFrames < 0.0f) {
            float rate = 1.0f - mAmbient.mBlendTime / -mAmbient.mBlendFrames;
            positionScale *= rate;
            rotationScale *= rate;
        }
        mAmbient.mBlendTime += Manager::GetInstance()->GetFrameStep() * mAmbient.mSpeed;
        if (mAmbient.mBlendTime > fabsf(mAmbient.mBlendFrames)) {
            mAmbient.mBlendFrames = 0.0f;
        }

        atn::Vector3 position = mPosition;
        atn::Vector3 target = mTarget;
        const atn::XSCameraAnimation* animation = mAmbient.mFile->GetInstance(0);
        if (mAmbient.mFrame >= animation->GetEndFrame()) {
            mAmbient.mFrame -= animation->GetEndFrame();
        }
        if (mAmbient.mIsAbsolute) {
            atn::Vector3 rotation = animation->GetRotation(mAmbient.mFrame);
            atn::DegreeToRadian(rotation);
            rotation *= rotationScale;
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(atn::EulerMatrix(rotation.x, rotation.y, rotation.z));
            target = position + direction;
            position = animation->GetPosition(mAmbient.mFrame) * positionScale;
        } else {
            atn::Vector3 rotation = animation->GetRotation(mAmbient.mFrame);
            atn::DegreeToRadian(rotation);
            rotation *= rotationScale;
            atn::Vector3 direction = target - position;
            direction.Transform(atn::EulerMatrix(rotation.x, rotation.y, rotation.z));
            target = position + direction;
            atn::Vector3 last = animation->GetPosition(mAmbient.mFrame >= 1.0f ? mAmbient.mFrame - 1.0f : 0.0f);
            position += (animation->GetPosition(mAmbient.mFrame) - last) * positionScale;
        }
        mPosition = position;
        mTarget = target;
        mAmbient.mFrame += Manager::GetInstance()->GetFrameStep() * mAmbient.mSpeed;
    }
}

// 0x801151A4
void Camera::UpdateFirstPerson() {
    float stick = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
        stick += -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_Y, 0);
    }
    if (SetConfig::GetInstance() && SetConfig::GetInstance()->GetCamera().IsReverseY()) {
        stick *= -1.0f;
    }
    stick = MIN(1.0f, MAX(-1.0f, stick));
    if (fabsf(stick) > 0.2f) {
        float amount;
        float sign;
        SplitSign(stick, amount, sign);
        amount = (amount - 0.2f) / 0.8f;
        if (SetConfig::GetInstance()) {
            amount *= SetConfig::GetInstance()->GetCamera().GetRotSpeedRate();
        }
        amount *= sign * mControlSpeed;
        mRotation.x += amount;
        mRotation.x = atn::NormalizeAngle(mRotation.x);
        if (fabsf(mRotation.x) > mRotationLimit.x) {
            mRotation.x = mRotationLimit.x * (mRotation.x > 0.0f ? 1.0f : -1.0f);
        }
    }

    stick = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
        stick += -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
    }
    if (SetConfig::GetInstance() && SetConfig::GetInstance()->GetCamera().IsReverseX()) {
        stick *= -1.0f;
    }
    stick = MIN(1.0f, MAX(-1.0f, stick));
    if (fabsf(stick) > 0.2f) {
        float amount;
        float sign;
        SplitSign(stick, amount, sign);
        amount = (amount - 0.2f) / 0.8f;
        if (SetConfig::GetInstance()) {
            amount *= SetConfig::GetInstance()->GetCamera().GetRotSpeedRate();
        }
        amount *= sign * mControlSpeed;
        mRotation.y += amount;
        mRotation.y = atn::NormalizeAngle(mRotation.y);
        if (fabsf(mRotation.y) > mRotationLimit.y) {
            mRotation.y = mRotationLimit.y * (mRotation.y > 0.0f ? 1.0f : -1.0f);
        }
    }

    // The picture swings a little.
    atn::Vector3 front = mBaseDirection;
    front.y = 0.0f;
    front.Normalize();
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    atn::Vector3 side = up.Cross(front);
    float swing = sinf(3.0f * atn::math::DegreeToRadian(Manager::s_Instance->mSeekFrames % 360 - 180));
    atn::Quaternion pitch = atn::RotQuaternion(side, mRotation.x + 0.01f * swing);
    atn::Quaternion yaw = atn::RotQuaternion(up, mRotation.y);
    atn::Quaternion rotation = pitch * yaw;
    atn::Matrix3x4 matrix = atn::QuatMatrix(rotation);
    matrix.m[0][3] = atn::constant::VEC3_ZERO.x;
    matrix.m[1][3] = atn::constant::VEC3_ZERO.y;
    matrix.m[2][3] = atn::constant::VEC3_ZERO.z;
    atn::Vector3 direction = mBaseDirection;
    direction.Transform(matrix);
    direction.Normalize();
    direction *= 50.0f;
    direction += mNewPosition;
    mNewTarget = direction;
}

// 0x80115704
void Camera::UpdateMovable() {
    float stick = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    if (fabsf(stick) > 0.2f) {
        float amount;
        float sign;
        SplitSign(stick, amount, sign);
        amount = (amount - 0.2f) / 0.8f;
        amount *= mPathSpeed * (amount * sign);
        mPathRate += amount;
    }
    mPathRate = atn::Max(0.0f, atn::Min(1.0f, mPathRate));
}

// 0x801157DC
void Camera::UpdatePosition() {
    if (Manager::GetInstance()->GetFrameStep() <= 0.0f) {
        return;
    }
    if (mFlag.mIsImmediate) {
        FollowTarget(mNewTarget);
        mPosition = mNewPosition;
        mRotation.z = mNewRoll;
        mInterpolationTime = mTransition.mFrames;
        return;
    }
    float frames = mTransition.mFrames;
    float count = frames - mInterpolationTime;
    if (count <= 0.0f) {
        FollowTarget(mNewTarget);
        mPosition = mNewPosition;
        mRotation.z = mNewRoll;
    } else {
        float rate = Manager::s_Instance->GetTransCurveValue(mInterpolationCurve, 1.0f - count / frames);
        float pathRate = 1.0f - count / frames;
        count = frames - rate * frames;
        // Not used, but the function computes and compares it.
        pathRate = Manager::s_Instance->GetMoveCurveValue(mPathCurve, pathRate);
        float pathCount = frames - pathRate * frames;
        count /= Manager::GetInstance()->GetFrameStep();
        pathCount /= Manager::GetInstance()->GetFrameStep();
        if (count <= 1.0f) {
            count = 0.0f;
        }
        if (pathCount <= 1.0f) {
            pathCount = 0.0f;
        }
        atn::Vector3 target = Step(mTarget, mNewTarget, count);
        FollowTarget(target);
        atn::Vector3 position;
        if (mTransition.mType == Transition::TYPE_AROUND_TARGET) {
            // Around the target.
            float oldLength = GetDistanceXZ(mPosition, mTarget);
            float newLength = GetDistanceXZ(mNewPosition, mNewTarget);
            float length = Step(oldLength, newLength, count);
            atn::Vector3 from = mPosition - mTarget;
            from.y = 0.0f;
            from.Normalize();
            atn::Vector3 to = mNewPosition - mNewTarget;
            to.y = 0.0f;
            to.Normalize();
            float oldAngle = atan2f(from.z, from.x);
            float newAngle = atan2f(to.z, to.x);
            float angle = Step(oldAngle, newAngle, count);
            float height = Step(mPosition.y, mNewPosition.y, count);
            position.x = cosf(angle);
            position.y = 0.0f;
            position.z = sinf(angle);
            position.x *= length;
            position.z *= length;
            position.y = height;
            position.x += target.x;
            position.z += target.z;
        } else if (mTransition.mType == Transition::TYPE_KEEP_DISTANCE) {
            float oldLength = GetDistanceXZ(mPosition, mTarget);
            float newLength = GetDistanceXZ(mNewPosition, mNewTarget);
            float length = Step(oldLength, newLength, count);
            float height = Step(mPosition.y, mNewPosition.y, count);
            position = Step(mTarget + (mPosition - mTarget).GetNormalize(),
                            mNewTarget + (mNewPosition - mNewTarget).GetNormalize(), count);
            position = position - target;
            position.y = 0.0f;
            position.Normalize();
            position.x *= length;
            position.z *= length;
            position.y = height;
            position.x += target.x;
            position.z += target.z;
        } else {
            position = Step(mPosition, mNewPosition, count);
        }
        mPosition = position;
        mRotation.z = Step(mRotation.z, mNewRoll, count);
        mInterpolationTime += Manager::GetInstance()->GetFrameStep();
    }
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    atn::Vector3 direction = mTarget - mPosition;
    if (!(fabsf(direction.GetSquareLength()) < FLT_EPSILON)) {
        up.Transform(atn::RotMatrix(direction, mRotation.z));
    }
    mUpVector = up;
}

// 0x801162A4
void Camera::Update(int active) {
    int isFree = 0;
    if (Manager::GetInstance()->GetCurrentSequence() && Manager::GetInstance()->GetCurrentSequence()->IsCameraFree()) {
        isFree = 1;
    }
    switch (mMode) {
    case MODE_GAMEPLAY:
        return;
    case MODE_TARGET: {
        float rate = Manager::GetInstance()->GetMoveCurveValue(mPathCurve, mPathRate);
        mNewPosition = mPositionLocalisation.GetPosition(rate);
        mNewTarget = mTargetLocalisation.GetPosition(rate);
        UpdatePosition();
        break;
    }
    case MODE_ZOOM:
        mNewTarget = mTargetLocalisation.GetPosition(0.0f);
        UpdatePosition();
        break;
    case MODE_FIRST_PERSON:
        if (0.0f == mBaseDirection.GetSquareLength()) {
            mBaseDirection.z = 1.0f;
        }
    case 6:
        mNewPosition = mPositionLocalisation.GetPosition(0.0f);
        UpdateFirstPerson();
        UpdatePosition();
        isFree = 0;
        break;
    case MODE_MOVABLE:
        UpdateMovable();
        isFree = 0;
    case MODE_PATH: {
        float rate = Manager::GetInstance()->GetMoveCurveValue(mPathCurve, mPathRate);
        mNewPosition = mPositionLocalisation.GetPosition(rate);
        mNewTarget = mTargetLocalisation.GetPosition(rate);
        UpdatePosition();
        break;
    }
    }
    UpdateMotion();
    UpdateShake();
    UpdateFocus();

    // The player looks around: the target and the angle of view are changed for this picture only.
    atn::Vector3 oldTarget(GetTarget());
    float oldAngle = GetAngleOfView();
    float sign;
    float x = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
        x += -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
    }
    if (SetConfig::GetInstance() && SetConfig::GetInstance()->GetCamera().IsReverseX()) {
        x *= -1.0f;
    }
    x = MIN(1.0f, MAX(-1.0f, x));
    if (atn::Abs(x) > 0.2f) {
        SplitSign(x, x, sign);
        x = (x - 0.2f) / 0.8f;
        if (SetConfig::GetInstance()) {
            x *= SetConfig::GetInstance()->GetCamera().GetRotSpeedRate();
        }
        x *= sign;
    }
    float y = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
        y += -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_Y, 0);
    }
    if (SetConfig::GetInstance() && SetConfig::GetInstance()->GetCamera().IsReverseY()) {
        y *= -1.0f;
    }
    y = MIN(1.0f, MAX(-1.0f, y));
    if (atn::Abs(y) > 0.2f) {
        SplitSign(y, y, sign);
        y = (y - 0.2f) / 0.8f;
        if (SetConfig::GetInstance()) {
            y *= SetConfig::GetInstance()->GetCamera().GetRotSpeedRate();
        }
        y *= sign;
    }
    float zoom = 0.0f;
    if (Config::Order()->GetKeyInput().On(CharaPadData::ACTION_GUARD)) {
        zoom = 1.0f;
    }
    mLookAround.x += 0.075f * (x - mLookAround.x);
    mLookAround.y += 0.075f * (y - mLookAround.y);
    mLookAround.z += 0.075f * (zoom - mLookAround.z);
    if (isFree) {
        atn::Vector2 angle;
        float rate = atn::Lerp(0.2f, 1.0f,
                               MAX(0.0f, MIN(1.0f, (GetAngleOfView() - atn::math::DegreeToRadian(15.0f)) /
                                                       atn::math::DegreeToRadian(25.0f))));
        angle.x = rate * (mLookAround.y * atn::math::DegreeToRadian(8.0f));
        angle.y = rate * (mLookAround.x * atn::math::DegreeToRadian(8.0f));
        atn::Vector3 position(GetPosition());
        atn::Vector3 target(GetTarget());
        atn::Vector3 direction = target - position;
        float length = direction.GetLength();
        atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
        rotation.x = MAX(-0.99f * ((float)M_PI / 2.0f),
                         MIN(0.99f * ((float)M_PI / 2.0f), atn::NormalizeAngle(rotation.x + angle.x)));
        rotation.y = atn::NormalizeAngle(rotation.y + angle.y);
        target = position + atn::Vector3(0.0f, 0.0f, length).GetTransformed(atn::EulerMatrix(rotation));
        SetTarget(target);
        float angleOfView = GetAngleOfView();
        SetFov(angleOfView * (1.0f - 0.5f * mLookAround.z));
    }
    if (mGameBlendTime < mGameBlendFrames && mGameBlendFrames > 0.0f) {
        mGameBlendTime += 1.0f;
        float rate = MIN(1.0f, mGameBlendTime / mGameBlendFrames);
        SetPosition(atn::Lerp(mGameCamera.GetPosition(), GetPosition(), rate));
        SetTarget(atn::Lerp(mGameCamera.GetTarget(), GetTarget(), rate));
        SetFov(atn::Lerp(mGameCamera.GetAngleOfView(), GetAngleOfView(), rate));
    }
    CalcMatrix();
    if (active && !IsDisabled()) {
        atn::RenderManager::Order()->SetCamera(*this);
        if (atn::SoundManager::Order()) {
            atn::Vector3 rotation(GetRotation());
            rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
            atn::Vector3 position(GetPosition());
            atn::SoundManager::Order()->UpdateListener(position, rotation);
        }
    }
    SetTarget(oldTarget);
    SetFov(oldAngle);
}

// 0x80116E7C
bool Camera::IsProcessing() const {
    return mMode != MODE_GAMEPLAY && mFlag.mIsDisabled != 1;
}

}  // namespace Event
