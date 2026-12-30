#pragma once
#ifndef ATN_CAMERA_H
#define ATN_CAMERA_H

#include "atn/Frustum.h"
#include "atn/Matrix3x4.h"
#include "atn/Matrix4x4.h"
#include "atn/Vector3.h"

namespace atn {

// sizeof 0x1F4 (GameCamera holds them at +0x000, +0x1F4 and +0xA20).
// The method names and the two enum names are in LastWorld_tools.rso; the enumerators are not, their names
// are descriptive.
// Member names without a source in their comment are descriptive.
class Camera {
public:
    enum CAM_TYPE {
        CAM_TYPE_LOOK_AT = 0,   // position, target and up vector give the matrix (0x8004B3F0)
        CAM_TYPE_ROTATION = 1,  // position and angles give the matrix, target and up vector (0x8004B9B8)
        CAM_TYPE_ROLL = 2,      // position, target and the angle around the view axis (0x8004B6F0)
        CAM_TYPE_MAX = 0x7FFFFFFF
    };
    enum CAM_PROJECTION {
        CAM_PROJECTION_PERSPECTIVE = 0,  // perspective (0x8004BD54)
        CAM_PROJECTION_ORTHO = 1,        // orthographic (0x8004BDF0)
        CAM_PROJECTION_MAX = 0x7FFFFFFF
    };

    // 0x8004B290; 0x80477DAC is the call without arguments.
    Camera(CAM_TYPE type = CAM_TYPE_LOOK_AT, CAM_PROJECTION projection = CAM_PROJECTION_PERSPECTIVE);
    ~Camera();  // 0x8004B338

    void CalcMatrix();  // 0x8004B378, matrices and frustum from the values above them
    // Not in the game: moves only the far plane of a calculated camera, whose view stays as it is.
    void ChangeFarClip(float farClip);
    // 0x8004BF64: moves the camera with the controller and calculates the matrices.
    // True if a stick or trigger was used.
    int PadControl(float moveSpeed, float rotateSpeed);

    // Inlined in the game, out of line in the RSO.
    const Vector3& GetPosition() const { return mPosition; }
    const Vector3& GetTarget() const { return mTarget; }
    // Direction it looks in. Inlined in BattleCharaTask::UpdateAimTarget, StartSkill and CalcShotPosition,
    // the name is descriptive.
    Vector3 GetDirection() const { return (mTarget - mPosition).GetNormalize(); }
    const Vector3& GetRotation() const { return mRotation; }  // 0x80116E6C, name descriptive, weak
    const Vector3& GetUpVector() const { return mUpVector; }
    float GetAngleOfView() const { return mAngleOfView; }
    float GetNearClip() const { return mNearClip; }
    float GetFarClip() const { return mFarClip; }
    // The four of the orthographic projection are not in the RSO, their names are descriptive (0x800748D8).
    float GetTop() const { return mTop; }
    float GetBottom() const { return mBottom; }
    float GetLeft() const { return mLeft; }
    float GetRight() const { return mRight; }
    // weak at 0x80385B40, name descriptive: from the position to the target
    float GetLength() const { return mLength; }
    const Frustum& GetFrustum() const { return mFrustum; }  // 0x800F80A0, the name is descriptive
    void SetPosition(const Vector3& position) { mPosition = position; }
    void SetTarget(const Vector3& target) { mTarget = target; }
    void SetUpVector(const Vector3& up) { mUpVector = up; }
    // The setters with three floats and the ones of the orthographic projection are not in the RSO; the names are
    // descriptive (0x804A9E4C to 0x804A9EAC).
    void SetProjection(CAM_PROJECTION projection) { mProjection = projection; }
    void SetPosition(float x, float y, float z) { mPosition.Set(x, y, z); }
    void SetTarget(float x, float y, float z) { mTarget.Set(x, y, z); }
    void SetUpVector(float x, float y, float z) { mUpVector.Set(x, y, z); }
    void SetTop(float top) { mTop = top; }
    void SetBottom(float bottom) { mBottom = bottom; }
    void SetLeft(float left) { mLeft = left; }
    void SetRight(float right) { mRight = right; }
    const Matrix4x4& GetProjectionMtx() const { return mProjectionMtx; }  // 0x804ABEE4
    const Matrix3x4& GetViewMtx() const { return mViewMtx; }
    const Matrix3x4& GetInverseViewMtx() const { return mInverseViewMtx; }
    void SetAngleOfView(float angle) { mAngleOfView = angle; }
    void SetAspectRate(float aspect) { mAspectRate = aspect; }
    void SetNearClip(float nearClip) { mNearClip = nearClip; }
    void SetFarClip(float farClip) { mFarClip = farClip; }

    CAM_TYPE mType;              // +0x000
    CAM_PROJECTION mProjection;  // +0x004
    Vector3 mPosition;           // +0x008
    Vector3 mTarget;             // +0x014
    Vector3 mUpVector;           // +0x020, (0, 1, 0)
    Vector3 mRotation;           // +0x02C, (pi/4, pi/4, 0)
    float mRoll;                 // +0x038, angle around the view axis for CAM_TYPE_ROLL (0x8004B8C4)
    float mTop;                  // +0x03C, the next four are arguments of C_MTXOrtho (0x8004BDF0)
    float mBottom;               // +0x040
    float mLeft;                 // +0x044
    float mRight;                // +0x048
    float mLength;               // +0x04C, 1: distance of the position and the target
    float mAngleOfView;          // +0x050, radians, pi/6
    float mAspectRate;           // +0x054
    Matrix3x4 mViewMtx;          // +0x058
    Matrix4x4 mProjectionMtx;    // +0x088
    float mNearClip;             // +0x0C8, 1
    float mFarClip;              // +0x0CC, 10000
    Matrix3x4 mInverseViewMtx;   // +0x0D0 (0x8004BE74)
    Frustum mFrustum;            // +0x100
};

}  // namespace atn

#endif  // ATN_CAMERA_H
