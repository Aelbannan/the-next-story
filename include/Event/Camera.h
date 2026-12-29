#pragma once
#ifndef EVENT_CAMERA_H
#define EVENT_CAMERA_H

#include "Event/Path.h"
#include "atn/Camera.h"
#include "atn/Vector3.h"

namespace atn {
class XSCAObject;
}  // namespace atn

namespace Event {

class Actor;

// Camera of an event, sizeof 0x65C (0x801162A4 updates it). The name is in LastWorld_tools.rso, whose
// debug symbols have the types nested in it at the place of Manager::mCameras. In the member comments a quoted
// word is one of the parameter tables of the actions; the other member names are descriptive.
class Camera : public atn::Camera {
public:
    // Values of mMode. Names from the functions SetGameplayMode, SetTargetMode and so on.
    enum { MODE_GAMEPLAY = 0, MODE_TARGET = 1, MODE_FIRST_PERSON = 2, MODE_ZOOM = 3, MODE_PATH = 4, MODE_MOVABLE = 5 };
    // Place that the camera stands at or looks at: a point beside an actor or on a path. sizeof 0x18.
    // The name is in LastWorld_tools.rso, assigned by elimination.
    struct Localisation {
        // The caller 0x8055A4A8 passes no path in most modes; the copies of the offset show the parameter by value.
        Localisation(const Actor* actor = 0, int nodeId = 0, atn::Vector3 offset = atn::constant::VEC3_ZERO,
                     Path* path = 0)
            : mActor(actor), mNodeId(nodeId), mOffset(offset), mPath(path) {}

        atn::Vector3 GetPosition(float rate) const;  // 0x80112A00, the name is descriptive

        const Actor* mActor;   // +0x00
        int mNodeId;           // +0x04: CRC of the node name
        atn::Vector3 mOffset;  // +0x08: in the direction of the actor
        Path* mPath;           // +0x14
    };

    // The name is in LastWorld_tools.rso, whose debug symbols have it directly behind Camera. The names of the bits are
    // descriptive.
    union Flag {
        struct {
            unsigned int mIsImmediate : 1;  // it goes to the new position at once
            unsigned int mIsDisabled : 1;   // the renderer does not get this camera; never set
            unsigned int mHasInertia : 1;   // "camera.inertia": the target is followed only partly (mAccel)
            unsigned int mRest : 29;
        };
        unsigned int mAll;
    };

    // Change to a new position. The name is in LastWorld_tools.rso; the size of its record is that of two members
    // "type" and "frames".
    struct Transition {
        // Values of mType. Names descriptive.
        enum {
            TYPE_NONE = 0,
            TYPE_LINEAR = 1,
            TYPE_KEEP_DISTANCE = 2,  // to the target
            TYPE_AROUND_TARGET = 3
        };
        short mType;    // +0x00: TYPE_
        short mFrames;  // +0x02
    };

    // Shaking, sizeof 0x48. The name is in LastWorld_tools.rso, whose debug symbols have it between Transition and
    // Ambient. The names of the members are descriptive.
    struct Shake {
        atn::Vector3 mAmplitude;         // +0x00, "amp_x" to "amp_z"
        atn::Vector3 mFrequency;         // +0x0C, "frq_x" to "frq_z"
        float mAmplitudeRandom;          // +0x18, "amp_rnd"
        float mFrequencyRandom;          // +0x1C, "frq_rnd"
        atn::Vector3 mCurrentAmplitude;  // +0x20
        atn::Vector3 mCurrentFrequency;  // +0x2C
        atn::Vector3 mUnk38;             // +0x38
        float mTime;                     // +0x44: -1 while it does not shake
    };

    // Ambient of the camera (0x80114AB4), sizeof 0x20. The name is in LastWorld_tools.rso, whose debug symbols have it
    // between Shake and DOF and directly before atn::XSCAObject, the type of its first member.
    struct Ambient {
        Ambient()
            : mFile(0), mSpeed(1.0f), mFrame(1.0f), mPositionScale(1.0f), mRotationScale(1.0f), mBlendFrames(0.0f),
              mBlendTime(0.0f), mIsAbsolute(0) {}

        atn::XSCAObject* mFile;  // +0x00
        float mSpeed;            // +0x04
        float mFrame;            // +0x08
        float mPositionScale;    // +0x0C
        float mRotationScale;    // +0x10
        float mBlendFrames;      // +0x14: positive while it fades in, negative while it fades out
        float mBlendTime;        // +0x18
        int mIsAbsolute;         // +0x1C: the animation is the position itself, not a movement
    };

    // Depth of field that the RenderConfig gets (0x801144A8), sizeof 0x24. The name is in LastWorld_tools.rso.
    struct DOF {
        DOF()
            : mEnabled(0), mFarStart(0.0f), mFarEnd(0.0f), mNearStart(0.0f), mNearEnd(0.0f), mBlurHeight(1.5f),
              mBlurWidth(1.5f), mFrames(0) {}

        int mEnabled;       // +0x00
        float mFarStart;  // +0x04: the next four are distances, RenderConfig::Dof::mStart to mNearEnd
        float mFarEnd;      // +0x08, "far_end"
        float mNearStart;   // +0x0C, "near_start"
        float mNearEnd;     // +0x10, "near_end"
        float mBlurHeight;  // +0x14: RenderConfig::Dof::mBlurHeight
        float mBlurWidth;  // +0x18: RenderConfig::Dof::mBlurWidth
        int mFrames;        // +0x1C: frames until the values are reached
        int mClearFar;      // +0x20, "clear_far": RenderConfig::Dof::mClearFar
    };

    Camera();   // 0x80112254

    void Reset();                  // 0x80112784, name descriptive: turns everything off
    void ResetSetting();  // 0x80112840, name descriptive: takes the angle of view, the picture and the clipping again
    // 0x801128C4, name descriptive: takes the interpolation that was set with SetTransition
    void StartTransition(int reset);
    // 0x80112918, name descriptive: interpolation of the next change
    void SetTransition(int type, int frames, int curve);
    // Inlined three times in 0x801157DC and then removed by the linker; the name is descriptive.
    void FollowTarget(const atn::Vector3& target);
    // 0x80112974, name descriptive: follows the target only partly
    void SetInertia(float accel, float decel, int enable);
    void SetGameplayMode();        // 0x801129B4, name descriptive: the camera of the event is not used
    void SetPathRate(float rate);  // 0x801129C0, name descriptive: place on the way, 0 to 1
    // 0x80112B64, name descriptive: adds a point to a copy of a path
    void AddPathPoint(atn::Vector3 position, Path path, int keep);
    // The next functions set the mode.
    // 0x80112F5C, name descriptive: two points
    void SetTargetMode(const Localisation& position, const Localisation& target, int reset, int keep, int curve,
                       float roll);
    // 0x8011375C, name descriptive: controller
    void SetFirstPersonMode(const Localisation& position, int reset, float limitX, float limitY, float speed);
    // 0x801139E4, name descriptive: distance to a point
    void SetZoomMode(const Localisation& target, int reset, float distance, float roll);
    // 0x80113CD4, name descriptive: path
    void SetPathMode(const Localisation& position, const Localisation& target, int curve, int reset, float roll);
    // 0x801140A0, name descriptive: path and controller
    void SetMovableMode(Path* path, const Localisation& target, int curve, int reset, float speed, float start,
                        float roll);
    void EndFocus();               // 0x80114468, name descriptive: turns the depth of field off
    // 0x8011447C, name descriptive: on
    void StartFocus(int frames, int clearFar, float farStart, float farEnd, float nearStart, float nearEnd,
                    float blurHeight, float blurWidth);
    void UpdateFocus();            // 0x801144A8, name descriptive: updates it
    // 0x8011462C, name descriptive: starts or stops the shaking
    void SetShake(int enable, const atn::Vector3& amplitude, const atn::Vector3& frequency, float amplitudeRandom,
                  float frequencyRandom);
    void UpdateShake();            // 0x801146A4, name descriptive: updates it
    void UpdateMotion();           // 0x80114AB4, name descriptive: updates the animation
    void UpdateFirstPerson();      // 0x801151A4, name descriptive: turns with the controller
    void UpdateMovable();          // 0x80115704, name descriptive: moves along the path with the controller
    void UpdatePosition();         // 0x801157DC, name descriptive: moves to the new position
    void Update(int active);       // 0x801162A4, name descriptive: updates it
    void SetCamera(const atn::Camera& camera) { atn::Camera::operator=(camera); }  // inlined in 0x80487C3C, descriptive

    void SetBaseDirection(atn::Vector3 direction) { mBaseDirection = direction; }  // inlined in 0x8055A4A0
    // Fade of the camera animation, negative at the end. Inlined in Event::ActionCameraMotion::Notify;
    // the name is descriptive.
    void SetMotionFade(float frames) {
        mAmbient.mBlendFrames = frames;
        mAmbient.mBlendTime = 0.0f;
    }
    // Plays a camera animation, 0 ends it. Inlined in Event::ActionCameraMotion::Notify; the name is descriptive.
    void SetMotion(atn::XSCAObject* file, float speed, float positionScale, float rotationScale, float frame) {
        mAmbient.mFile = file;
        mAmbient.mSpeed = speed;
        mAmbient.mPositionScale = positionScale;
        mAmbient.mRotationScale = rotationScale;
        mAmbient.mFrame = frame;
        mAmbient.mIsAbsolute = 0;
    }

    bool IsProcessing() const;     // 0x80116E7C, the name is in LastWorld_tools.rso

    // Weak functions.
    void SetFov(float angle) {  // 0x80116BB8, name descriptive
        mFov = angle;
        SetAngleOfView(mFov);
    }
    int IsDisabled() const { return mFlag.mIsDisabled; }  // 0x80116BC8, name descriptive

    int mMode;                           // +0x1F4: 0 to 6
    Flag mFlag;                          // +0x1F8
    float mFov;                          // +0x1FC, "fov": set together with mAngleOfView
    float mControlSpeed;                 // +0x200: speed of the controller
    atn::Vector3 mNewPosition;           // +0x204: the place to go to
    Localisation mPositionLocalisation;  // +0x210
    atn::Vector3 mNewTarget;             // +0x228
    atn::Vector3 mLastTarget;            // +0x234: target before the change
    Localisation mTargetLocalisation;    // +0x240
    float mNewRoll;                      // +0x258
    atn::Vector3 mRotation;              // +0x25C: x and y from the controller, z is the roll
    atn::Vector3 mRotationLimit;         // +0x268
    atn::Vector3 mBaseDirection;         // +0x274: direction that mRotation starts from
    Transition mTransition;              // +0x280
    Transition mNextTransition;          // +0x284
    float mInterpolationTime;            // +0x288
    int mInterpolationCurve;             // +0x28C: Event::Manager::mTransCurves
    int mPathCurve;                      // +0x290: Event::Manager::mMoveCurves
    float mPathRate;                     // +0x294: 0 to 1
    float mPathSpeed;                    // +0x298
    Path mPositionPath;                  // +0x29C
    Path mTargetPath;                    // +0x320
    atn::Vector3 mUnk3A4;                // +0x3A4
    float mAccel;                        // +0x3B0, "accel": part of the way to the new target
    float mDecel;                        // +0x3B4, "decel"
    Shake mShake;                        // +0x3B8
    Ambient mAmbient;                    // +0x400
    DOF mFocus;                          // +0x420
    atn::Camera mGameCamera;             // +0x444: the camera of the game when the event starts (StartEventAtPoint)
    float mGameBlendTime;                // +0x638: 0
    float mGameBlendFrames;              // +0x63C: frames of the change from mGameCamera to this camera
    int mApHead;                         // +0x640, "ap_head": set with the mode 2 (0x8055A4A8)
    atn::Vector3 mLookAround;            // +0x644: what the player looks at beside the event: angles and zoom
    atn::Vector3 mUnk650;                // +0x650
};

}  // namespace Event

#endif  // EVENT_CAMERA_H
