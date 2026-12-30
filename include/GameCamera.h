#pragma once
#ifndef GAMECAMERA_H
#define GAMECAMERA_H

#include "CoopPlayers.h"
#include "Random.h"
#include "atn/MathConstant.h"
#include <macros.h>
#include <math.h>

#include "atn/Camera.h"
#include "atn/MindowsScopePtr.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"

namespace atn {
class XSCAObject;
}  // namespace atn

class CharaTask;

// sizeof 0xCAC, embedded in GameTask at +0x6C. No virtual functions.
// The class, its nested types (Param, ParamChangeSet, FixProgramParam, BackupParam, Shake, Attention, ProgramOffset)
// and its methods are named in LastWorld_tools.rso. The members of Param and FixProgramParam and the members marked
// "menu" have the names of the debug menu (0x8037E9E0, 0x8037ECF0); the others are descriptive.
namespace gs {
struct CameraBox;
}

// Member names without a source in their comment are descriptive.
class GameCamera {
public:
    // The names are the ones of the csv file (0x8037E12C) and the debug menu, or of the CTRL_SUB modes that select them
    // (0x8038F52C); the others are only numbered.
    enum Mode {
        MODE_DEFAULT = 0,
        MODE_CONTROL = 1,
        MODE_HIDE = 2,
        MODE_SHOOT = 3,
        MODE_CROUCH = 4,
        MODE_CHANT = 5,
        MODE_BIRD_VIEW = 6,
        MODE_WALL = 7,
        MODE_CHASE = 8,
        MODE_CHASE_REAR = 9,
        MODE_FIX = 10,
        MODE_FIX_ROT_Y = 11,
        MODE_12 = 12,
        MODE_THROWN = 13,
        MODE_THRUST_FOR_CRAB = 14,
        MODE_THRUST_FOR_KRAKEN = 15,
        MODE_16 = 16,
        MODE_17 = 17,
        MODE_18 = 18,
        MODE_19 = 19,
        MODE_THRUST_FOR_GHOUL = 20,
        MODE_MAX
    };

    // sizeof 0x3C.
    struct Param {
        Param() : mOffsetRotY(0.0f) {}

        // 0x8037F830: values from a to b; mCheckCollision is the one of a. The name is descriptive.
        void Lerp(const Param& a, const Param& b, float rate);

        float mLength;           // +0x00
        float mAngleOfView;      // +0x04
        float mPitch;            // +0x08
        float mOffsetX;          // +0x0C
        float mOffsetY;          // +0x10
        float mOffsetZ;          // +0x14
        float mCrouchOffset;     // +0x18
        float mMoveSpeed;        // +0x1C
        float mPitchSpeed;       // +0x20
        float mZoomSpeed;        // +0x24
        float mRollSpeed;        // +0x28
        float mAutoRollSpeed;    // +0x2C
        float mAutoLockOnSpeed;  // +0x30
        float mOffsetRotY;       // +0x34
        int mCheckCollision;     // +0x38
    };

    // Replaces the parameters while it is active, sizeof 0x48.
    struct ParamChangeSet {
        // Values of mState. Names descriptive.
        enum {
            STATE_OFF = 0,
            STATE_ON = 1,
            STATE_SPECIAL = 4  // a special attack, nothing else can replace it
        };
        ParamChangeSet() : mState(STATE_OFF) {}

        // The next four are weak functions; the names are descriptive.
        void Start(int state, const Param& param, float step) {  // 0x8037E89C
            if (mState != state && mState != STATE_SPECIAL) {
                mState = state;
                mParam = param;
                mStep = step;
                mRate = 1.0f;
            }
        }
        int IsActive() const { return mState != STATE_OFF; }  // 0x803829C0
        void End() { mState = STATE_OFF; }                    // 0x8032EC94
        void Update() {                               // 0x803829D4
            mRate -= mStep;
            mRate = MAX(0.0f, mRate);
        }
        // Inlined in GameTask::StartReplay; the name is descriptive.
        void Start(const Param& param, float rate, float step) {
            if (mState != STATE_ON && mState != STATE_SPECIAL) {
                mState = STATE_ON;
                mParam = param;
                mStep = step;
                mRate = rate;
            }
        }

        int mState;    // +0x00, STATE_
        float mRate;   // +0x04
        float mStep;   // +0x08
        Param mParam;  // +0x0C
    };

    // sizeof 0x20, cleared with memset by the constructor.
    struct FixProgramParam {
        // Inlined in GameCamera::StartFixProgram, the name is descriptive.
        void GetPoints(atn::Vector3& position, atn::Vector3& target) const {
            position = mPosition;
            target = mTarget;
        }

        atn::Vector3 mPosition;  // +0x00
        atn::Vector3 mTarget;    // +0x0C
        float mAngleOfView;      // +0x18
        int mPlayerOffset;       // +0x1C
    };

    // Camera position kept over a mode change (0x80383254), sizeof 0x28.
    struct BackupParam {
        atn::Vector3 mPosition;  // +0x00
        atn::Vector3 mTarget;    // +0x0C
        atn::Vector3 mDirection;  // +0x18, from the position to the target
        float mAngleOfView;      // +0x24
    };

    // Mode and place of the camera, kept over the camera after a battle (0x80378C44), sizeof 0x28.
    // The name is descriptive.
    struct BackupMode {
        int mMode;               // +0x00
        int mPrevMode;           // +0x04
        int mModeFrame;          // +0x08, GameCamera::mModeFrame
        atn::Vector3 mPosition;  // +0x0C
        atn::Vector3 mTarget;    // +0x18
        float mAngleOfView;      // +0x24
    };

    // sizeof 0x10, set by SetShake.
    struct Shake {
        Shake() : mTime(0), mFrame(0), mX(0.0f), mY(0.0f) {}  // 0x804533B4

        // Inlined in 52 places, for example gmk::ShakeCamera; the name is descriptive.
        void Start(int frame, float x, float y) {
            mTime %= 2;
            mFrame = frame;
            mX = x;
            mY = y;
        }

        void Update() {  // 0x80454538, the name is descriptive
            if (mTime < mFrame) {
                mTime++;
            }
        }

        // Inlined in LastCocoonEgg::UpdateMove; the name is descriptive.
        atn::Vector3 GetOffset() const {
            if (mTime >= mFrame) {
                return atn::constant::VEC3_ZERO;
            }
            float z = 0.7f * mY + 0.3f * mY * RANDOM_RATE();
            float x = 2.0f * mX * RANDOM_RATE() - mX;
            atn::Vector3 offset(x, 0.0f, z);
            if (mTime % 2 == 0) {
                offset = -offset;
            }
            offset *= (float)mTime / mFrame;
            return offset;
        }

        atn::Vector3 CalcOffset() const;  // 0x803933F4, name descriptive: random offset of this frame, it fades out

        bool IsActive() const { return mTime < mFrame; }  // inlined in GameCamera::ApplyShake, name is descriptive

        int mTime;  // +0x00, only its lowest bit is kept when a shake starts
        int mFrame;  // +0x04
        float mX;    // +0x08
        float mY;    // +0x0C
    };

    // Point that the camera turns to during special attacks, sizeof 0x2C.
    struct Attention {
        Attention()
            : mEnable(false), mPrevEnable(false), mTime(0), mDuration(15), mPosition(0.0f, 0.0f, 0.0f),
              mCurrentPosition(0.0f, 0.0f, 0.0f) {}

        // Inlined twice in GameCamera::ApplyAttention; the name is descriptive.
        float GetRate() const {
            return 0.5f * (1.0f - cosf((float)M_PI * MIN(MAX((float)mTime / mDuration, 0.0f), 1.0f)));
        }

        // Both are inlined in GameCamera::ApplyAttention, the names are descriptive:
        // the values of the camera, moved towards this point.
        atn::Vector3 UpdateTarget(const atn::Vector3& target) {
            float rate = GetRate();
            if (mEnable && mPrevEnable) {
                mCurrentPosition = atn::Lerp(mCurrentPosition, mPosition, rate);
            } else {
                mCurrentPosition = atn::Lerp(target, mPosition, rate);
            }
            return mCurrentPosition;
        }
        float UpdateAngleOfView(float angle) {
            float rate = GetRate();
            if (mEnable && mPrevEnable) {
                if (mAngleOfView > 0.0f) {
                    mCurrentAngleOfView = atn::Lerp(mCurrentAngleOfView, mAngleOfView, rate);
                } else {
                    mCurrentAngleOfView = atn::Lerp(mCurrentAngleOfView, angle, rate);
                }
            } else {
                if (mAngleOfView > 0.0f) {
                    mCurrentAngleOfView = atn::Lerp(angle, mAngleOfView, rate);
                } else {
                    mCurrentAngleOfView = angle;
                }
            }
            return mCurrentAngleOfView;
        }

        // Inlined where enemies start a special attack (0x8026210C); the name is descriptive.
        void Start(const atn::Vector3& position, bool immediate = false, float angleOfView = 0.0f) {
            mPrevEnable = mEnable;
            mEnable = true;
            mPosition = position;
            mAngleOfView = angleOfView;
            mTime = immediate ? mDuration : 0;
        }

        bool mEnable;            // +0x00
        bool mPrevEnable;        // +0x01
        int mTime;               // +0x04, 0 to mDuration
        int mDuration;           // +0x08
        atn::Vector3 mPosition;  // +0x0C
        atn::Vector3 mCurrentPosition;  // +0x18
        float mAngleOfView;      // +0x24, angle of view, none if it is not above 0
        float mCurrentAngleOfView;  // +0x28, last angle of view
    };

    // sizeof 0x1C.
    struct ProgramOffset {
        ProgramOffset() : mPosition(0.0f, 0.0f, 0.0f), mTarget(0.0f, 0.0f, 0.0f), mAngleOfView(0.0f) {}

        atn::Vector3 mPosition;  // +0x00
        atn::Vector3 mTarget;    // +0x0C
        float mAngleOfView;      // +0x18
    };

    const Param& GetDefaultParam() const { return mDefaultParam; }  // 0x80122558, name descriptive, weak
    // Inlined where enemies start a special attack (0x802620A4); the name is descriptive.
    void StartParamChange(const Param& param, float step) {
        ParamChangeSet& set = mActionParamChange;
        if (set.mState != ParamChangeSet::STATE_SPECIAL) {
            set.mState = ParamChangeSet::STATE_SPECIAL;
            set.mParam = param;
            set.mStep = step;
            set.mRate = 1.0f;
        }
    }

    // Weak functions in the game: small functions inline them, large ones call them. The names are descriptive.
    void SetTargetChara(CharaTask* chara) { mTarget = chara; }  // 0x8026616C, name descriptive
    void StopAttention(int resetTime) {  // 0x80266174, name descriptive
        mAttention.mEnable = false;
        if (resetTime) {
            mAttention.mTime = 0;
        }
    }
    ParamChangeSet* GetActionParamChange() { return &mActionParamChange; }  // 0x8032ECA0, name descriptive
    // 0x8026610C, name descriptive: starts the attention. The default values are inferred from the open places.
    void StartAttention(const atn::Vector3& position, bool immediate = false, float angleOfView = 0.0f) {
        mAttention.Start(position, immediate, angleOfView);
    }
    Attention& GetAttention() { return mAttention; }  // 0x80266164, name descriptive

    // The debug folder shows the members of one camera and belongs to it: a copy has none, and an assignment leaves
    // both cameras theirs. Everything else is copied.
    class OwnMindows : public atn::MindowsScopePtr {
    public:
        OwnMindows() {}
        OwnMindows(const OwnMindows&) : atn::MindowsScopePtr() {}
        OwnMindows& operator=(const OwnMindows&) { return *this; }
    };

    GameCamera();   // 0x8037D8B8
    GameCamera(const GameCamera&) = default;
    GameCamera& operator=(const GameCamera&) = default;
    ~GameCamera();  // 0x8037DC68

    void InitParams();  // 0x8037DD00, name descriptive: default values of the parameters
    // Reads the parameters of one camera of a map from a csv file. The data stays valid after the call.
    void ReadParams(const char* data, unsigned int size, int id, int frame);  // 0x8037E12C, name descriptive
    void InitMindows();  // 0x8037E9E0, name descriptive: debug menu
    void AddParamFolder(const char* name, atn::MindowsFolder* parent, Param* param);  // 0x8037ECF0, name descriptive

    bool IsModeChanged() const { return mMode != mPrevMode; }  // inlined at 0x803A923C; the name is descriptive
    // Turns the camera behind the player. The names are in LastWorld_tools.rso. A negative speed is the one of the
    // SetConfig; immediate moves the camera at once.
    void StartRollBack(int immediate, int reset, float speed);                           // 0x8037EF30
    void StartRollBack(const CharaTask* player, int immediate, int reset, float speed);  // 0x8037EF48

    // 0x8037F690, name descriptive: turns the target of the camera to a position
    void TurnTo(const atn::Vector3& position);
    void TurnOnlyTo(const atn::Vector3& position);   // 0x8037F6D8, name descriptive: the same with mTurnOnly
    // 0x8037F724, name descriptive: changes mTurnTarget during the turn
    void ChangeTurnTarget(const atn::Vector3& position);
    void Update();                                   // 0x8037F744
    void UpdateDefault(const CharaTask* player);     // 0x8037F9AC, name descriptive: default, chase, 16, 17

    // Turns the target around an axis with a stick. The speed is kept from frame to frame.
    static void TurnTarget(float& speed, atn::Vector3& target, const atn::Vector3& center, const atn::Vector3& axis,
                           const Param& param, int slow, float stick, float rate);  // 0x80383F7C, name descriptive
    // 0x80390A88, name descriptive: moves the bird view with the sticks
    void ControlBirdView();
    // 0x80387DE4, name descriptive: bird view that follows the player (Config: AlwaysBirdview)
    void UpdateAlwaysBirdView(const CharaTask* player);

    // Every frame, one for each mode (table at 0x8074E114).
    void UpdateChaseRear(const CharaTask* player);  // 0x80382A1C, name descriptive: CHASE_REAR
    void UpdateControl(const CharaTask* player);  // 0x803830A8, name descriptive: CONTROL
    void UpdateHide(const CharaTask* player);   // 0x8038378C, name descriptive: HIDE
    void UpdateShoot(const CharaTask* player);  // 0x80384188, name descriptive: SHOOT
    void UpdateCrouch(const CharaTask* player);  // 0x80385B48, name descriptive: CROUCH
    void UpdateChant(const CharaTask* player);  // 0x80387548, name descriptive: CHANT
    void UpdateBirdView(const CharaTask* player);  // 0x80387910, name descriptive: BIRD_VIEW
    void UpdateWallUp(const CharaTask* player);  // 0x803884B8, name descriptive: 7, WallUp
    void UpdateFix(const CharaTask* player);    // 0x80388A88, name descriptive: FIX
    void UpdateFixRotY(const CharaTask* player);  // 0x80388C44, name descriptive: FIX_ROT_Y
    void UpdateMode12(const CharaTask* player);  // 0x80389060, name descriptive: 12
    void UpdateThrown(const CharaTask* player);  // 0x80389210, name descriptive: 13
    void UpdateThrustForCrab(const CharaTask* player);  // 0x803893A0, name descriptive: 14
    void UpdateThrustForKraken(const CharaTask* player);  // 0x8038952C, name descriptive: 15
    void UpdateFixProgram(const CharaTask* player);  // 0x80389678, name descriptive: 18, 19
    void UpdateThrustForGhoul(const CharaTask* player);  // 0x803897EC, name descriptive: 20
    // Change into a mode, called each frame until mPrevMode is mMode (table at 0x8074E018).
    void StartDefault(const CharaTask* player);  // 0x80389A00, name descriptive: DEFAULT, 16, 17
    void StartChaseRear(const CharaTask* player);  // 0x8038A1B8, name descriptive: CHASE_REAR
    void StartChase(const CharaTask* player);   // 0x8038A1D8, name descriptive: CHASE
    void StartControl(const CharaTask* player);  // 0x8038A200, name descriptive: CONTROL
    void StartHide(const CharaTask* player);    // 0x8038A5F0, name descriptive: HIDE
    void StartShoot(const CharaTask* player);   // 0x8038B148, name descriptive: SHOOT
    void StartCrouch(const CharaTask* player);  // 0x8038B650, name descriptive: CROUCH
    void StartChant(const CharaTask* player);   // 0x8038BD78, name descriptive: CHANT
    void StartBirdView(const CharaTask* player);  // 0x8038C070, name descriptive: BIRD_VIEW
    void StartWallUp(const CharaTask* player);  // 0x8038C5B0, name descriptive: 7, WallUp
    void StartFix(const CharaTask* player);     // 0x8038C928, name descriptive: FIX
    void StartFixRotY(const CharaTask* player);  // 0x8038CD94, name descriptive: FIX_ROT_Y
    void StartMode12(const CharaTask* player);  // 0x8038D1C0, name descriptive: 12
    void StartThrown(const CharaTask* player);  // 0x8038D4D4, name descriptive: 13
    void StartThrustForCrab(const CharaTask* player);  // 0x8038D854, name descriptive: 14
    void StartThrustForKraken(const CharaTask* player);  // 0x8038DBE4, name descriptive: 15
    void StartFixProgram(const CharaTask* player);  // 0x8038DDE0, name descriptive: 18, 19
    void StartThrustForGhoul(const CharaTask* player);  // 0x8038DF5C, name descriptive: 20

    // Moves the camera from the values at the start of the mode to the ones given.
    // 0x8038AEF0, name descriptive
    void MoveFromBackup(const atn::Vector3& newPosition, const atn::Vector3& newTarget, const CharaTask* player,
                        int checkColli, float newAngle, float rate);
    // Collisions of the camera. The base is the point that the camera must be able to see.
    // 0x8038E23C, name descriptive
    void CheckCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                        const atn::Vector3& target);
    void CheckChantCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                             const atn::Vector3& target, const atn::Vector3& base);  // 0x8038E540, name descriptive
    void CheckBirdViewCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                                atn::Vector3& target, const atn::Vector3& base);  // 0x8038E9B0, name descriptive
    // 0x803903E0, name descriptive: moves the target of the bird view
    void SetBirdViewTarget(const atn::Vector3& target, float rotationY, int leaveWall);
    void SetMode(int mode);      // 0x80389838, the name is descriptive
    // 0x80389884, name descriptive: sets mMapMode and swaps the values of the RenderConfig
    void SetRestoreMode(int mode);
    void RestoreMode() { SetMode(mMapMode); }  // 0x80390374, name descriptive, weak
    void CheckModeChange(const CharaTask* player);  // chooses the mode by the action of the player
    void SetModeParam(const Param& param, int mode);  // 0x8038EF94, name descriptive: replaces the parameters of a mode

    // Applies the effects to mCamera and passes the result to the RenderManager.
    void ApplyEffects(int swing = 1, int shake = 1, int attention = 1, int move = 1);  // 0x80392964, name descriptive
    void ApplySwing();                        // 0x803918EC, name descriptive: swing (mAmbientCamera)
    void ApplyShake();                        // 0x803920C8, name descriptive: mShake
    void ApplyAttention();                    // 0x80392510, name descriptive: mAttention
    void ApplyInterpolation();                // 0x80392FE8, name descriptive: movement from mMoveCamera
    void ApplyProgramOffset();                // 0x803928C0, name descriptive: mProgramOffset
    void SaveMode(BackupMode& backup) const;     // 0x80392C94, name descriptive
    void LoadMode(const BackupMode& backup);     // 0x80392CE0, name descriptive
    // 0x80392D2C, name descriptive: starts a movement from another camera
    void StartInterpolation(const atn::Camera& camera, float speed);
    void DrawDebugInfo();                     // 0x8039328C, name descriptive
    void StopEffects();                       // 0x803933A4, name descriptive

    // Turns to the target of GameCamera::TurnTo, six frames long. Inlined in GameCamera::UpdateShoot and UpdateCrouch,
    // the name is descriptive.
    void UpdateTurn(const Param& param) {
        mTurnFrame++;
        if (mTurnFrame > 6) {
            mTurnFrame = 6;
        }
        float rate = mTurnFrame / 6.0f;
        float angle = atn::Lerp(mTurnStartAngleOfView, 0.6f * param.mAngleOfView, rate);
        atn::Vector3 target = atn::Lerp(mTurnStartTarget, mTurnTarget, rate);
        mCamera.SetAngleOfView(angle);
        mCamera.SetTarget(target);
        mCamera.CalcMatrix();
        ApplyEffects(1, 1, 0, 0);
    }

    // Inlined in 52 places, for example gmk::ShakeCamera; the name is descriptive.
    void SetShake(int frame, float x, float y) {
        CoopPlayers::ShakeSecond(frame, x, y);
        mShake.mTime %= 2;
        mShake.mFrame = frame;
        mShake.mX = x;
        mShake.mY = y;
    }

    // Always inlined; the name is descriptive.
    void SetProgramOffset(const ProgramOffset& offset) { mProgramOffset = offset; }
    void ClearProgramOffset() {
        mProgramOffset.mPosition.Set(0.0f, 0.0f, 0.0f);
        mProgramOffset.mTarget.Set(0.0f, 0.0f, 0.0f);
        mProgramOffset.mAngleOfView = 0.0f;
    }

    const atn::Vector3& GetBirdViewTarget() const { return mBirdViewTarget; }  // inlined in SetBirdViewTarget
    float GetBirdViewRotationY() const { return mBirdViewRotationY; }  // inlined in GameCamera::UpdateAlwaysBirdView
    int GetMode() const { return mMode; }                        // 0x803D6F70, weak
    // Does the camera show what the player looks at? Inlined in gmk/RandomItem.cpp and gmk/WindyItem.cpp; descriptive.
    bool IsLookMode() const {
        int mode = GetMode();
        return mode == MODE_CONTROL || mode == MODE_SHOOT || mode == MODE_CROUCH;
    }
    const atn::Camera& GetCamera() const { return mCamera; }  // 0x803D6EEC, weak
    // Inlined in chr::ControlThrust::ControlThrust (stack layout), the name is descriptive.
    void KeepView() { mThrustOffset = mCamera.GetPosition() - mCamera.GetTarget(); }

    atn::Camera mCamera;               // +0x000, the camera that is drawn
    atn::Camera mDrawCamera;           // +0x1F4
    Param mLerpParam;                  // +0x3E8
    ParamChangeSet mMapParamChange;    // +0x424
    ParamChangeSet mActionParamChange;  // +0x46C, used by the special attacks of enemies (0x8025922C)
    ParamChangeSet mBirdViewParamChange;  // +0x4B4, used by GameTask (0x803731E8)
    FixProgramParam mFixProgramParam;  // +0x4FC
    Param mDefaultParam;               // +0x51C, menu "Default"
    Param mControlParam;               // +0x558, menu "Control"
    Param mHideParam;                  // +0x594, menu "Hide"
    Param mShootParam;                 // +0x5D0, menu "Shoot"
    Param mCrouchParam;                // +0x60C, menu "Crouch"
    Param mChantParam;                 // +0x648, menu "Chant"
    Param mBirdViewParam;              // +0x684, menu "BirdView"
    Param mChaseParam;                 // +0x6C0, menu "Chase"
    Param mChaseRearParam;             // +0x6FC, menu "ChaseRear"
    Param mFixParam;                   // +0x738, menu "Fix"
    Param mFixRotYParam;               // +0x774, menu "FixRotY"
    Param mWallUpParam;                // +0x7B0, menu "WallUp"
    OwnMindows mMindows;               // +0x7EC
    int mDrawDebugInfo;                // +0x7F0, menu
    int mIsRollBack;                   // +0x7F4
    float mRollBackRotationY;          // +0x7F8, not set by the constructor
    int GetPrevMode() const { return mPrevMode; }
    int mMode;                         // +0x7FC, set by GameCamera::SetMode
    int mPrevMode;                     // +0x800
    int mMapMode;                      // +0x804
    int mModeFrame;                    // +0x808
    BackupParam mBackupParam;          // +0x80C
    CharaTask* mTarget;                // +0x834, character that the camera looks at
    int mIsTurning;                    // +0x838, 1 = turn with the values below (GameCamera::TurnTo)
    int mTurnFrame;                    // +0x83C
    atn::Vector3 mTurnTarget;          // +0x840
    atn::Vector3 mTurnStartTarget;     // +0x84C, target of mCamera when GameCamera::TurnTo was called
    int mTurnOnly;                     // +0x858
    float mTurnStartAngleOfView;       // +0x85C, angle of view at that time
    CharaTask* mTurnChara;             // +0x860, character that the camera turns to while the player aims
    float mTurnCharaRate;              // +0x864, 0 to 1
    atn::Vector3 mBaseTarget;          // +0x868, target without the side offset
    float mAimOffsetX;                 // +0x874
    float mAimOffsetY;                 // +0x878
    float mAimOffsetZ;                 // +0x87C
    int mInterpCount;                  // +0x880
    atn::Vector3 mSavedPosition;       // +0x884
    atn::Vector3 mSavedTarget;         // +0x890, target of the shoot camera
    int mCollisionFrame;               // +0x89C
    float mBirdViewRotationY;          // +0x8A0, pi
    atn::Vector3 mBirdViewTarget;      // +0x8A4, drawn as a sphere
    atn::Vector3 mUnk8B0;              // +0x8B0, copy of mBirdViewTarget (0x80387DE4); never read
    atn::Vector3 mBirdViewStart;       // +0x8BC, copy of mBirdViewTarget (0x803903E0)
    float mBirdViewHeight;             // +0x8C8
    int mBirdViewLeaveWall;            // +0x8CC
    int mUnk8D0;                       // +0x8D0, -1, only set by the constructor
    int mForceBirdViewTarget;          // +0x8D4
    float mBirdViewLockOnSpeed;        // +0x8D8, menu
    float mBirdViewLockOnLength;       // +0x8DC, menu
    int mBirdViewMovable;              // +0x8E0, 1
    int mBirdViewCheckCollision;       // +0x8E4
    int mBirdViewWideRange;            // +0x8E8
    int mChaseModeChanged;             // +0x8EC
    int mSkipCollision;                // +0x8F0
    atn::XSCAObject* mAmbientCamera;     // +0x8F4, ambient camera of the map (MapTask::Query)
    float mAmbientFrame;               // +0x8F8
    float mAmbientRate;                // +0x8FC, 1
    Shake mShake;                      // +0x900
    Attention mAttention;              // +0x910
    ProgramOffset mProgramOffset;      // +0x93C
    float mThrustRate;                 // +0x958, set to 1.0 by chr::ControlThrustForCocoon (0x80196548)
    float mThrustLengthRate;           // +0x95C, 1
    atn::Vector3 mThrustOffset;        // +0x960, set by chr::ControlThrust (0x8019356C)
    float mRollVelocity;               // +0x96C
    float mRollAcceleration;           // +0x970
    float mRollTurn;                   // +0x974
    atn::Vector3 mIdealPosition;       // +0x978
    int mStickFrame;                   // +0x984
    float mPlayerSpeed;                // +0x988
    atn::Vector3 mPositionHistory[8];  // +0x98C
    float mInterpSpeed;                // +0x9EC, menu
    int mInterpFrame;                  // +0x9F0, menu
    int mCollisionMode;                // +0x9F4, menu
    atn::Vector3 mHipsPosition;        // +0x9F8, position of the node "hips" (GameCamera::StartShoot)
    float mPadDisableAngle;            // +0xA04, menu
    int mPadDisableFrame;              // +0xA08, menu
    float mStickPitch;                 // +0xA0C, the next five are cleared when the mode changes
    float mStickPitchSpeed;            // +0xA10
    float mStickRollSpeed;             // +0xA14
    float mAimSpeedX;                  // +0xA18
    float mAimSpeedY;                  // +0xA1C
    atn::Camera mMoveCamera;           // +0xA20, written by GameCamera::StartInterpolation
    float mMoveRate;                   // +0xC14, -1
    float mMoveSpeed;                  // +0xC18, not set by the constructor
    float mAimOffsetZAdd;              // +0xC1C
    const gs::CameraBox* mCameraBox;           // +0xC20, last argument of MapTask::SetCameraId
    atn::RenderConfig::Dof mSavedDof;             // +0xC24, saved values
    atn::RenderConfig::Dof mBoxDof;               // +0xC54, values while mCameraBox is active
    int mIsBoxDof;                     // +0xC84, 1 while mBoxDof is in use
    atn::Vector2 mStickHistory[3];     // +0xC88
    float mRollDelayRate;              // +0xCA0
    float mRollTurnLimit;              // +0xCA4
    float mRollBackSpeed;              // +0xCA8, 1
};

#endif  // GAMECAMERA_H
