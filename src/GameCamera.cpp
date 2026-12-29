#include "GameCamera.h"

#include <string.h>

#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "ChaseManager.h"
#include "Protector.h"
#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "Random.h"
#include "SetConfig.h"
#include "SkillEffect.h"
#include "TacView.h"
#include "TownTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "atn/XSCAObject.h"
#include "atn/XSCameraAnimation.h"
#include "MP/Manager2.h"
#include "chr/ControlMagic.h"

// The next two are inlined where the camera collides; the names are descriptive.
static inline bool HasCeiling() {
    return GameTask::instance_ && GameTask::instance_->GetCurrentMap() &&
           GameTask::instance_->GetCurrentMap()->mHasCeiling;
}

static inline float GetBirdViewHeight() {
    if (GameTask::instance_ && GameTask::instance_->GetCurrentMap()) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map->GetMapId() == 3) {
            return 10.0f;
        }
        if (map->GetMapId() == db::DUNGEON_SHIPWRECK && map->GetMapSubId() == 2) {
            return 8.0f;
        }
    }
    return 30.0f;
}

// Center of the sphere that moves with the bird view, inlined in GameCamera::ControlBirdView. The name is descriptive.
static inline atn::Vector3 GetBirdViewCenter(const atn::Vector3& position) {
    float radius = Config::instance_->GetCameraRadius();
    atn::Vector3 center = position;
    center.y += radius;
    if (!HasCeiling()) {
        center.y += GetBirdViewHeight();
    }
    return center;
}

// The stick has left the direction that it had in the last three frames.
// Inlined in GameCamera::UpdateDefault, the name is descriptive.
static inline bool HasTurned(const atn::Vector2& stick, const atn::Vector2* history) {
    bool turned = false;
    for (int i = 0; i < 3; i++) {
        if (stick.Dot(history[i]) > 0.0f) {
            turned = false;
        } else {
            turned = true;
            break;
        }
    }
    return turned;
}

// Weight of point i of a uniform cubic B-spline at t. Inlined in GameCamera::UpdateDefault, the name is descriptive.
static inline float GetSplineWeight(float t, int i) {
    t = t - i;
    if (t < 0.0f) {
        t = -t;
    }
    float weight;
    if (t < 1.0f) {
        weight = (3.0f * t * t * t - 6.0f * t * t + 4.0f) / 6.0f;
    } else if (t < 2.0f) {
        float rest = t - 2.0f;
        weight = -rest * rest * rest / 6.0f;
    } else {
        weight = 0.0f;
    }
    return weight;
}

// Attribute of the floor below a position, inlined in GameCamera::UpdateAlwaysBirdView. The name is descriptive.
static inline int GetFloor(const atn::Vector3& position) {
    int floor = -1;
    atn::Vector3 start = position;
    atn::Vector3 end = position;
    start.y += 5.0f;
    end.y -= 5.0f;
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0, 0)) {
        if (entry.mAttribute) {
            floor = entry.mAttribute->mId;
        }
    } else if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::Vector3(0.0f, 0.0f, 0.0f), 20.0f,
                                                        atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0, 0)) {
        if (entry.mAttribute) {
            floor = entry.mAttribute->mId;
        }
    }
    return floor;
}

// 0x8037D8B8
GameCamera::GameCamera()
    : mCamera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_PERSPECTIVE),
      mDrawCamera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_PERSPECTIVE), mDrawDebugInfo(0),
      mIsRollBack(0), mMode(MODE_DEFAULT), mMapMode(0), mModeFrame(0), mTarget(0), mIsTurning(0), mTurnFrame(0),
      mTurnTarget(0.0f, 0.0f, 0.0f), mTurnStartTarget(0.0f, 0.0f, 0.0f), mTurnOnly(0), mInterpCount(0),
      mSavedPosition(0.0f, 0.0f, 0.0f), mSavedTarget(0.0f, 0.0f, 0.0f), mCollisionFrame(0),
      mBirdViewRotationY(3.1415927f), mBirdViewTarget(0.0f, 0.0f, 0.0f), mUnk8B0(0.0f, 0.0f, 0.0f),
      mBirdViewStart(0.0f, 0.0f, 0.0f), mBirdViewHeight(0.0f), mBirdViewLeaveWall(0), mUnk8D0(-1),
      mForceBirdViewTarget(0), mBirdViewLockOnSpeed(0.03f), mBirdViewLockOnLength(16.0f), mBirdViewMovable(1),
      mBirdViewCheckCollision(0), mBirdViewWideRange(0), mChaseModeChanged(0), mSkipCollision(0), mAmbientCamera(0),
      mAmbientFrame(0.0f), mAmbientRate(1.0f), mThrustRate(0.0f), mThrustLengthRate(1.0f), mRollVelocity(0.0f),
      mRollAcceleration(0.0f), mRollTurn(0.0f), mStickFrame(0), mPlayerSpeed(0.0f), mInterpSpeed(0.25f),
      mInterpFrame(10), mCollisionMode(1), mPadDisableAngle(atn::math::DegreeToRadian(40.0f)), mPadDisableFrame(15),
      mStickPitch(0.0f), mStickPitchSpeed(0.0f), mStickRollSpeed(0.0f), mAimSpeedX(0.0f), mAimSpeedY(0.0f),
      mMoveCamera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_PERSPECTIVE), mMoveRate(-1.0f),
      mAimOffsetZAdd(0.0f),
      mCameraBox(0), mIsBoxDof(0), mRollDelayRate(0.0f), mRollTurnLimit(0.0f), mRollBackSpeed(1.0f) {
    mCamera.SetAspectRate(atn::GraphicsDevice::instance_->GetAspect());
    mPrevMode = mMode;
    memset(&mFixProgramParam, 0, sizeof(mFixProgramParam));
    InitParams();
    InitMindows();

    mBoxDof.mStart = 400.0f;
    mBoxDof.mEnd = 500.0f;
    mBoxDof.mNearStart = 30.0f;
    mBoxDof.mNearEnd = 10.0f;
    for (int i = 0; i < 3; i++) {
        mStickHistory[i].x = mStickHistory[i].y = 0.0f;
    }
    for (int i = 0; i < 8; i++) {
        mPositionHistory[i].x = mPositionHistory[i].y = mPositionHistory[i].z = 0.0f;
    }
}

// 0x8037DC68
GameCamera::~GameCamera() {}

// 0x8037DD00
void GameCamera::InitParams() {
    mDefaultParam.mLength = 32.0f;
    mDefaultParam.mAngleOfView = atn::math::DegreeToRadian(65.0f);
    mDefaultParam.mPitch = atn::math::DegreeToRadian(5.0f);
    mDefaultParam.mOffsetX = 5.0f;
    mDefaultParam.mOffsetY = 16.0f;
    mDefaultParam.mOffsetZ = 0.0f;
    mDefaultParam.mCrouchOffset = 0.0f;
    mDefaultParam.mMoveSpeed = 0.4f;
    mDefaultParam.mPitchSpeed = 0.3f;
    mDefaultParam.mZoomSpeed = 0.1f;
    mDefaultParam.mRollSpeed = 0.3f;
    mDefaultParam.mAutoRollSpeed = 0.03f;
    mDefaultParam.mAutoLockOnSpeed = 0.04f;
    mDefaultParam.mCheckCollision = 1;

    mControlParam.mLength = 50.0f;
    mControlParam.mAngleOfView = atn::math::DegreeToRadian(60.0f);
    mControlParam.mPitch = 0.0f;
    mControlParam.mOffsetX = 0.0f;
    mControlParam.mOffsetY = 15.0f;
    mControlParam.mOffsetZ = 0.0f;
    mControlParam.mCrouchOffset = 0.0f;
    mControlParam.mMoveSpeed = 0.05f;
    mControlParam.mPitchSpeed = 0.0f;
    mControlParam.mZoomSpeed = 0.1f;
    mControlParam.mRollSpeed = 0.0f;
    mControlParam.mAutoRollSpeed = 0.0f;
    mControlParam.mAutoLockOnSpeed = 0.0f;
    mControlParam.mCheckCollision = 0;

    mHideParam.mLength = 15.0f;
    mHideParam.mAngleOfView = atn::math::DegreeToRadian(45.0f);
    mHideParam.mPitch = 0.0f;
    mHideParam.mOffsetX = 5.0f;
    mHideParam.mOffsetY = 15.0f;
    mHideParam.mOffsetZ = 0.0f;
    mHideParam.mCrouchOffset = 5.0f;
    mHideParam.mMoveSpeed = 0.4f;
    mHideParam.mPitchSpeed = 0.3f;
    mHideParam.mZoomSpeed = 0.1f;
    mHideParam.mRollSpeed = 0.3f;
    mHideParam.mAutoRollSpeed = 0.01f;
    mHideParam.mAutoLockOnSpeed = 0.0f;
    mHideParam.mCheckCollision = 1;

    mShootParam.mLength = 50.0f;
    mShootParam.mAngleOfView = atn::math::DegreeToRadian(45.0f);
    mShootParam.mPitch = 0.0f;
    mShootParam.mOffsetX = 4.0f;
    mShootParam.mOffsetY = 6.5f;
    mShootParam.mOffsetZ = -6.0f;
    mShootParam.mCrouchOffset = 0.0f;
    mShootParam.mMoveSpeed = 0.05f;
    mShootParam.mPitchSpeed = 0.0f;
    mShootParam.mZoomSpeed = 0.1f;
    mShootParam.mRollSpeed = 0.0f;
    mShootParam.mAutoRollSpeed = 0.01f;
    mShootParam.mAutoLockOnSpeed = 0.0f;
    mShootParam.mCheckCollision = 1;

    mCrouchParam.mLength = 50.0f;
    mCrouchParam.mAngleOfView = atn::math::DegreeToRadian(45.0f);
    mCrouchParam.mPitch = 0.0f;
    mCrouchParam.mOffsetX = 4.0f;
    mCrouchParam.mOffsetY = 18.0f;
    mCrouchParam.mOffsetZ = -10.0f;
    mCrouchParam.mCrouchOffset = 7.0f;
    mCrouchParam.mMoveSpeed = 0.05f;
    mCrouchParam.mPitchSpeed = 0.0f;
    mCrouchParam.mZoomSpeed = 0.1f;
    mCrouchParam.mRollSpeed = 0.0f;
    mCrouchParam.mAutoRollSpeed = 0.01f;
    mCrouchParam.mAutoLockOnSpeed = 0.0f;
    mCrouchParam.mCheckCollision = 1;

    mChantParam.mLength = 20.0f;
    mChantParam.mAngleOfView = atn::math::DegreeToRadian(50.0f);
    mChantParam.mPitch = 0.0f;
    mChantParam.mOffsetX = 8.0f;
    mChantParam.mOffsetY = 60.0f;
    mChantParam.mOffsetZ = -15.0f;
    mChantParam.mCrouchOffset = 40.0f;
    mChantParam.mMoveSpeed = 0.1f;
    mChantParam.mPitchSpeed = 0.0f;
    mChantParam.mZoomSpeed = 0.0f;
    mChantParam.mRollSpeed = 0.0f;
    mChantParam.mAutoRollSpeed = 0.01f;
    mChantParam.mAutoLockOnSpeed = 0.0f;
    mChantParam.mCheckCollision = 1;

    mBirdViewParam.mLength = 120.0f;
    mBirdViewParam.mAngleOfView = atn::math::DegreeToRadian(60.0f);
    mBirdViewParam.mPitch = atn::math::DegreeToRadian(70.0f);
    mBirdViewParam.mOffsetX = 0.0f;
    mBirdViewParam.mOffsetY = 0.0f;
    mBirdViewParam.mOffsetZ = 0.0f;
    mBirdViewParam.mCrouchOffset = 0.0f;
    mBirdViewParam.mMoveSpeed = 0.4f;
    mBirdViewParam.mPitchSpeed = 0.3f;
    mBirdViewParam.mZoomSpeed = 0.1f;
    mBirdViewParam.mRollSpeed = 0.3f;
    mBirdViewParam.mAutoRollSpeed = 0.01f;
    mBirdViewParam.mAutoLockOnSpeed = 0.0f;
    mBirdViewParam.mCheckCollision = 0;

    mWallUpParam.mOffsetX = 0.0f;
    mWallUpParam.mOffsetY = 30.0f;
    mWallUpParam.mOffsetZ = 20.0f;
    mWallUpParam.mAngleOfView = atn::math::DegreeToRadian(65.0f);

    mChaseParam.mLength = 38.0f;
    mChaseParam.mAngleOfView = atn::math::DegreeToRadian(65.0f);
    mChaseParam.mPitch = atn::math::DegreeToRadian(20.0f);
    mChaseParam.mOffsetX = 5.0f;
    mChaseParam.mOffsetY = 16.0f;
    mChaseParam.mOffsetZ = 0.0f;
    mChaseParam.mCrouchOffset = 0.0f;
    mChaseParam.mMoveSpeed = 0.4f;
    mChaseParam.mPitchSpeed = 0.3f;
    mChaseParam.mZoomSpeed = 0.1f;
    mChaseParam.mRollSpeed = 0.3f;
    mChaseParam.mAutoRollSpeed = 0.03f;
    mChaseParam.mAutoLockOnSpeed = 0.04f;
    mChaseParam.mCheckCollision = 1;

    mChaseRearParam = mChaseParam;
    mChaseRearParam.mOffsetX = 0.0f;
    mChaseRearParam.mAutoRollSpeed = 0.1f;

    mFixParam = mDefaultParam;
    mFixParam.mOffsetX = 0.0f;
    mFixParam.mOffsetY = 30.0f;
    mFixParam.mOffsetZ = 0.0f;
    mFixParam.mCrouchOffset = 16.0f;

    mFixRotYParam = mDefaultParam;
    mFixRotYParam.mRollSpeed = 0.0f;

    mAmbientCamera = 0;
    mAmbientRate = 1.0f;
    mAmbientFrame = 0.0f;
    mMapParamChange.End();
}

// 0x8037E12C
void GameCamera::ReadParams(const char* data, unsigned int size, int id, int frame) {
    Param prevParam = mDefaultParam;
    atn::Csv csv(data, size);
    while (csv.NextLine()) {
        if (id != atoi(csv.GetNextCell())) {
            continue;
        }

        const char* cell = csv.GetNextCell();
        int type = -1;
        int mode = -1;
        if (strcmp(cell, "gun") == 0) {
            type = -1;  // the same as an unknown name
        } else if (strcmp(cell, "sword") == 0) {
            type = 1;
        }
        if (type < 0) {
            continue;
        }

        cell = csv.GetNextCell();
        if (strcmp(cell, "default") == 0) {
            mode = MODE_DEFAULT;
        } else if (strcmp(cell, "hide") == 0) {
            mode = MODE_HIDE;
        } else if (strcmp(cell, "shoot") == 0) {
            mode = MODE_SHOOT;
        } else if (strcmp(cell, "crouch") == 0) {
            mode = MODE_CROUCH;
        } else if (strcmp(cell, "control") == 0) {
            mode = MODE_CONTROL;
        } else if (strcmp(cell, "chant") == 0) {
            mode = MODE_CHANT;
        } else if (strcmp(cell, "birdView") == 0) {
            mode = MODE_BIRD_VIEW;
        } else if (strcmp(cell, "chase") == 0) {
            mode = MODE_CHASE;
        } else if (strcmp(cell, "chaseRear") == 0) {
            mode = MODE_CHASE_REAR;
        } else if (strcmp(cell, "fix") == 0) {
            mode = MODE_FIX;
        } else if (strcmp(cell, "fixRotY") == 0) {
            mode = MODE_FIX_ROT_Y;
        }
        if (mode < 0) {
            continue;
        }

        Param param;
        param.mLength = atn::atof(csv.GetNextCell());
        param.mAngleOfView = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        param.mPitch = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        param.mOffsetX = atn::atof(csv.GetNextCell());
        param.mOffsetY = atn::atof(csv.GetNextCell());
        param.mOffsetZ = atn::atof(csv.GetNextCell());
        param.mCrouchOffset = atn::atof(csv.GetNextCell());
        param.mMoveSpeed = atn::atof(csv.GetNextCell());
        param.mPitchSpeed = atn::atof(csv.GetNextCell());
        param.mZoomSpeed = atn::atof(csv.GetNextCell());
        param.mRollSpeed = atn::atof(csv.GetNextCell());
        param.mAutoRollSpeed = atn::atof(csv.GetNextCell());
        param.mAutoLockOnSpeed = atn::atof(csv.GetNextCell());
        param.mCheckCollision = mode != MODE_BIRD_VIEW;
        SetModeParam(param, mode);

        if (mode == MODE_DEFAULT) {
            Config::PlayerConfig player = Config::instance_->GetPlayerConfig();
            player.mLockOnLen = 60.0f + atn::atof(csv.GetNextCell());
            player.mLockOnReleaseLen = 60.0f + atn::atof(csv.GetNextCell());
            Config::instance_->SetPlayerConfig(player);
        }
        if (mode == MODE_FIX_ROT_Y) {
            frame = 30;
            if (GameTask::instance_ && !GameTask::instance_->mStateFrame) {
                frame = 0;
            }
            mMapParamChange.End();
        }
        if (mMode != mode) {
            mMapParamChange.End();
        }
    }

    if (frame > 0) {
        mMapParamChange.Start(1, prevParam, 1.0f / frame);
    }
}

// 0x8037E9E0
void GameCamera::InitMindows() {
    atn::MindowsFolder* folder = mMindows.CreateFolder("GameCamera");
    AddParamFolder("Default", folder, &mDefaultParam);
    AddParamFolder("Hide", folder, &mHideParam);
    AddParamFolder("Shoot", folder, &mShootParam);
    AddParamFolder("Crouch", folder, &mCrouchParam);
    AddParamFolder("Control", folder, &mControlParam);
    AddParamFolder("Chant", folder, &mChantParam);
    AddParamFolder("BirdView", folder, &mBirdViewParam);
    AddParamFolder("WallUp", folder, &mWallUpParam);
    AddParamFolder("Chase", folder, &mChaseParam);
    AddParamFolder("ChaseRear", folder, &mChaseRearParam);
    AddParamFolder("Fix", folder, &mFixParam);
    AddParamFolder("FixRotY", folder, &mFixRotYParam);
    folder->AddBool("DrawDebugInfo", &mDrawDebugInfo, 0, 0);
    folder->AddRadian("PadDisableAngle", &mPadDisableAngle, 0.0f, 180.0f, 1.0f, 0, 0);
    folder->AddInt("PadDisableFrame", &mPadDisableFrame, 0, 300, 1, 0, 0);
    folder->AddFloat("BirdViewLockOnSpeed", &mBirdViewLockOnSpeed, 0.0f, 100.0f, 0.01f, 0, 0);
    folder->AddFloat("BirdViewLockOnLength", &mBirdViewLockOnLength, 0.0f, 100.0f, 0.01f, 0, 0);
    folder->AddInt("CollisionMode", &mCollisionMode, 0, 2, 1, 0, 0);
    folder->AddInt("InterpFrame", &mInterpFrame, 1, 999, 1, 0, 0);
    folder->AddFloat("InterpSpeed", &mInterpSpeed, 0.0f, 1.0f, 0.001f, 0, 0);

    atn::MindowsFolder* fixProgram = folder->AddFolder("FixProgram");
    fixProgram->AddVector3("Position", &mFixProgramParam.mPosition, -10000.0f, 10000.0f, 1.0f, 0, 0);
    fixProgram->AddVector3("Target", &mFixProgramParam.mTarget, -10000.0f, 10000.0f, 1.0f, 0, 0);
    fixProgram->AddRadian("AngleOfView", &mFixProgramParam.mAngleOfView, -10000.0f, 10000.0f, 1.0f, 0, 0);
    fixProgram->AddBool("PlayerOffset", &mFixProgramParam.mPlayerOffset, 0, 0);
}

// 0x8037ECF0
void GameCamera::AddParamFolder(const char* name, atn::MindowsFolder* parent, Param* param) {
    atn::MindowsFolder* folder = parent->AddFolder(name);
    folder->AddFloat("Length", &param->mLength, 1.0f, 10000.0f, 5.0f, 0, 0);
    folder->AddRadian("AngleOfView", &param->mAngleOfView, 0.0f, 90.0f, 5.0f, 0, 0);
    folder->AddRadian("Pitch", &param->mPitch, -90.0f, 90.0f, 5.0f, 0, 0);
    folder->AddFloat("OffsetX", &param->mOffsetX, -1000.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddFloat("OffsetY", &param->mOffsetY, -1000.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddFloat("OffsetZ", &param->mOffsetZ, -1000.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddFloat("CrouchOffset", &param->mCrouchOffset, -1000.0f, 1000.0f, 1.0f, 0, 0);
    folder->AddFloat("MoveSpeed", &param->mMoveSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("PitchSpeed", &param->mPitchSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("ZoomSpeed", &param->mZoomSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("RollSpeed", &param->mRollSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("AutoRollSpeed", &param->mAutoRollSpeed, 0.0f, 1.0f, 0.001f, 0, 0);
    folder->AddFloat("AutoLockOnSpeed", &param->mAutoLockOnSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddRadian("OffsetRotY", &param->mOffsetRotY, -180.0f, 180.0f, 1.0f, 0, 0);
}

// 0x8037EF30
void GameCamera::StartRollBack(int immediate, int reset, float speed) {
    StartRollBack(PlayerManager::instance_->GetCharaTop(), immediate, reset, speed);
}

// 0x8037EF48
void GameCamera::StartRollBack(const CharaTask* player, int immediate, int reset, float speed) {
    if (mMode == MODE_DEFAULT || mMode == MODE_CHASE) {
        mIsRollBack = 1;
        mRollBackSpeed = speed;
        if (mRollBackSpeed < 0.0f) {
            mRollBackSpeed = SetConfig::instance_->GetCamera().mTurnSpeed;
        }

        mRollBackRotationY = player->GetRotation().y;
        if (player->GetHide() || player->GetModel()->GetMotionNo(0) == MOTION_ID::CH_IMN10_00) {
            mRollBackRotationY += (float)M_PI;
        }
        CharaTask* target = player->mLockOnTarget ? player->mLockOnTarget : player->GetLookTarget();
        if (target) {
            atn::Vector3 direction = target->GetPosition() - player->GetPosition();
            if (direction.GetSquareLength() > 0.00001f) {
                direction.Normalize();
                atn::DirectionToRotation(direction);
                mRollBackRotationY = direction.y;
            }
        }
        mRollBackRotationY = atn::NormalizeAngle(mRollBackRotationY);

        if (reset) {
            mStickPitch = 0.0f;
            mStickPitchSpeed = 0.0f;
            mStickRollSpeed = 0.0f;
        }
        if (Config::instance_->GetPlayerConfig().mAlwaysBirdview && !reset) {
            mIsRollBack = 0;
        }

        if (immediate) {
            atn::Vector3 position = mCamera.GetPosition();
            atn::Vector3 target = mCamera.GetTarget();
            target = player->GetPosition();
            target.y += mDefaultParam.mOffsetY;
            mBaseTarget = target;
            target.x += mDefaultParam.mOffsetX * cosf((float)M_PI + player->GetRotation().y);
            target.z += -mDefaultParam.mOffsetX * sinf((float)M_PI + player->GetRotation().y);
            position.Set(0.0f, 0.0f, 1.0f);
            position.Transform(
                atn::EulerMatrix(-mDefaultParam.mPitch, (float)M_PI + player->GetRotation().y, 0.0f));
            position *= mDefaultParam.mLength;
            position += target;
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, target, position,
                                                          atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                position = entry.mPosition;
            }
            mCamera.SetPosition(position);
            mCamera.SetTarget(target);
            mCamera.SetAngleOfView(mDefaultParam.mAngleOfView);
            mCamera.CalcMatrix();
            ApplyEffects();
            Config::instance_->GetKeyInput().ResetCameraRotation();
        }
        mInterpCount = 0;
    }
}

// 0x8037F690
void GameCamera::TurnTo(const atn::Vector3& position) {
    mIsTurning = 1;
    mTurnFrame = 0;
    mTurnTarget = position;
    mTurnStartTarget = mCamera.GetTarget();
    mTurnStartAngleOfView = mCamera.GetAngleOfView();
    mTurnChara = 0;
}

// 0x8037F6D8
void GameCamera::TurnOnlyTo(const atn::Vector3& position) {
    mTurnOnly = 1;
    mIsTurning = 1;
    mTurnFrame = 0;
    mTurnTarget = position;
    mTurnStartTarget = mCamera.GetTarget();
    mTurnStartAngleOfView = mCamera.GetAngleOfView();
    mTurnChara = 0;
}

// 0x8037F724
void GameCamera::ChangeTurnTarget(const atn::Vector3& position) {
    mTurnTarget = position;
    mTurnChara = 0;
}

// 0x8037F744
void GameCamera::Update() {
    typedef void (GameCamera::*Function)(const CharaTask*);
    static const Function start[MODE_MAX] = {
        &GameCamera::StartDefault,         &GameCamera::StartControl,    &GameCamera::StartHide,
        &GameCamera::StartShoot,           &GameCamera::StartCrouch,     &GameCamera::StartChant,
        &GameCamera::StartBirdView,        &GameCamera::StartWallUp,     &GameCamera::StartChase,
        &GameCamera::StartChaseRear,       &GameCamera::StartFix,        &GameCamera::StartFixRotY,
        &GameCamera::StartMode12,          &GameCamera::StartThrown,     &GameCamera::StartThrustForCrab,
        &GameCamera::StartThrustForKraken, &GameCamera::StartDefault,    &GameCamera::StartDefault,
        &GameCamera::StartFixProgram,      &GameCamera::StartFixProgram, &GameCamera::StartThrustForGhoul,
    };
    static const Function update[MODE_MAX] = {
        &GameCamera::UpdateDefault,         &GameCamera::UpdateControl,    &GameCamera::UpdateHide,
        &GameCamera::UpdateShoot,           &GameCamera::UpdateCrouch,     &GameCamera::UpdateChant,
        &GameCamera::UpdateBirdView,        &GameCamera::UpdateWallUp,     &GameCamera::UpdateDefault,
        &GameCamera::UpdateChaseRear,       &GameCamera::UpdateFix,        &GameCamera::UpdateFixRotY,
        &GameCamera::UpdateMode12,          &GameCamera::UpdateThrown,     &GameCamera::UpdateThrustForCrab,
        &GameCamera::UpdateThrustForKraken, &GameCamera::UpdateDefault,    &GameCamera::UpdateDefault,
        &GameCamera::UpdateFixProgram,      &GameCamera::UpdateFixProgram, &GameCamera::UpdateThrustForGhoul,
    };

    const CharaTask* player = PlayerManager::instance_->GetCharaTop();
    mCamera.SetNearClip(atn::RenderConfig::instance_->mCameraNearClip);
    mCamera.SetFarClip(atn::RenderConfig::instance_->mCameraFarClip);
    if (mPrevMode != mMode) {
        (this->*start[mMode])(player);
    } else {
        (this->*update[mMode])(player);
    }

    if (mShake.mTime < mShake.mFrame) {
        mShake.mTime++;
    }
    if (mAttention.mEnable) {
        mAttention.mTime = MIN(mAttention.mTime + 1, mAttention.mDuration);
    } else {
        mAttention.mTime = MAX(mAttention.mTime - 2, 0);
    }
}

// 0x8037F830
void GameCamera::Param::Lerp(const Param& a, const Param& b, float rate) {
    mLength = atn::Lerp(a.mLength, b.mLength, rate);
    mAngleOfView = atn::Lerp(a.mAngleOfView, b.mAngleOfView, rate);
    mPitch = atn::Lerp(a.mPitch, b.mPitch, rate);
    mOffsetX = atn::Lerp(a.mOffsetX, b.mOffsetX, rate);
    mOffsetY = atn::Lerp(a.mOffsetY, b.mOffsetY, rate);
    mOffsetZ = atn::Lerp(a.mOffsetZ, b.mOffsetZ, rate);
    mCrouchOffset = atn::Lerp(a.mCrouchOffset, b.mCrouchOffset, rate);
    mMoveSpeed = atn::Lerp(a.mMoveSpeed, b.mMoveSpeed, rate);
    mPitchSpeed = atn::Lerp(a.mPitchSpeed, b.mPitchSpeed, rate);
    mZoomSpeed = atn::Lerp(a.mZoomSpeed, b.mZoomSpeed, rate);
    mRollSpeed = atn::Lerp(a.mRollSpeed, b.mRollSpeed, rate);
    mAutoRollSpeed = atn::Lerp(a.mAutoRollSpeed, b.mAutoRollSpeed, rate);
    mAutoLockOnSpeed = atn::Lerp(a.mAutoLockOnSpeed, b.mAutoLockOnSpeed, rate);
    mCheckCollision = a.mCheckCollision;
    mOffsetRotY = atn::Lerp(a.mOffsetRotY, b.mOffsetRotY, rate);
}

// 0x8037F9AC
void GameCamera::UpdateDefault(const CharaTask* player) {
    if (Config::instance_->GetPlayerConfig().mAlwaysBirdview) {
        UpdateAlwaysBirdView(player);
        return;
    }

    const Param* param = &mDefaultParam;
    if (mMode == MODE_CHASE) {
        param = &mChaseParam;
    }
    if (mMapParamChange.IsActive()) {
        mMapParamChange.Update();
        mLerpParam.Lerp(*param, mMapParamChange.mParam, mMapParamChange.mRate);
        param = &mLerpParam;
        if (mMapParamChange.mRate < mMapParamChange.mStep) {
            mMapParamChange.End();
        }
    }
    if (mActionParamChange.IsActive()) {
        mActionParamChange.Update();
        mLerpParam.Lerp(mActionParamChange.mParam, *param, mActionParamChange.mRate);
        param = &mLerpParam;
    }

    atn::Vector3 oldPosition = mCamera.GetPosition();
    atn::Vector3 position = oldPosition;
    for (int i = 0; i < 8; i++) {
        if (0.0f == mPositionHistory[i].x) {
            mPositionHistory[i] = oldPosition;
        }
    }
    for (int i = 7; i > 0; i--) {
        mPositionHistory[i] = mPositionHistory[i - 1];
    }
    if (mInterpCount > 0) {
        position = mIdealPosition;
    }
    atn::Vector3 target;
    atn::Vector3 center;
    target = mBaseTarget;
    atn::Vector3 direction = target - position;
    float length = direction.GetLength();
    float angle = mCamera.GetAngleOfView();
    if (length > 0.0001f) {
        direction.Normalize();
    } else {
        position.z += 1.0f;
        direction.Set(0.0f, 0.0f, -1.0f);
    }
    atn::Vector3 rotation = atn::GetRotationFromDirection(-direction);
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    angle += (param->mAngleOfView - angle) * param->mZoomSpeed;

    const atn::Vector3& playerPosition = player->GetControlPosition();
    atn::Vector3 playerRotation = player->GetRotation();
    target = playerPosition;
    target.y += param->mOffsetY;
    center = target;
    mBaseTarget = target;
    if (player->GetHide() || player->GetModel()->GetMotionNo(0) == MOTION_ID::CH_IMN10_00) {
        playerRotation.y += (float)M_PI;
    }
    if (mChaseModeChanged) {
        rotation.y += (float)M_PI;
    }

    atn::Vector3 newRotation(-(param->mPitch + mStickPitch), rotation.y, 0.0f);
    atn::Vector3 offset(0.0f, 0.0f, param->mLength);
    offset.Transform(atn::EulerMatrix(newRotation));
    atn::Vector3 newPosition;
    newPosition = offset + target;

    float moveX = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    float moveY = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Abs(moveX) > 0.2f || atn::Abs(moveY) > 0.2f) {
        mStickFrame++;
        if (mStickFrame >= 40) {
            mStickFrame = 40;
        }
    } else {
        mStickFrame--;
        if (mStickFrame <= 0) {
            mStickFrame = 0;
        }
    }

    // Turns behind the player.
    const CharaTask* lockTarget = player->mLockOnTarget ? player->mLockOnTarget : player->GetLookTarget();
    if (lockTarget || mTarget) {
        const CharaTask* lookAt = mTarget ? mTarget : lockTarget;
        atn::Vector3 lockDirection = lookAt->GetPosition() - player->GetPosition();
        lockDirection.y = 0.0f;
        float distance = lockDirection.GetLength();
        if (distance > 0.001f && atn::Abs(0.5f * param->mOffsetX / distance) < 1.0f) {
            lockDirection.Normalize();
            atn::DirectionToRotation(lockDirection);
            float side = 4.0f * (float)asin(0.5f * param->mOffsetX / distance);
            lockDirection.y += MIN(atn::math::DegreeToRadian(15.0f), MAX(-atn::math::DegreeToRadian(15.0f), side));
            float turn =
                -atn::NormalizeAngle(newRotation.y - atn::NormalizeAngle((float)M_PI + lockDirection.y));
            atn::Vector3 newOffset = position - target;
            newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
            float speed = mIsRollBack ? param->mRollSpeed : param->mAutoLockOnSpeed;
            if (mTarget) {
                speed *= 1.5f;
            }
            float frames = SetConfig::instance_->GetCamera().mRotDelay / 10.0f;
            mRollTurnLimit += 1.0f / frames;
            if (mRollTurnLimit > (float)M_PI) {
                mRollTurnLimit = (float)M_PI;
            }
            if (atn::Abs(turn) > mRollTurnLimit) {
                if (turn >= 0.0f) {
                    turn = mRollTurnLimit;
                } else {
                    turn = -mRollTurnLimit;
                }
            }
            mRollVelocity = turn * speed;
            mRollAcceleration = 0.0f;
            newRotation.y += mRollVelocity;
            newOffset.Transform(atn::RotMatrix('y', newRotation.y));
            newPosition = newOffset + target;
            if (mIsRollBack && atn::Abs(turn) < 0.2f) {
                mIsRollBack = 0;
            }
        }
    } else if (mIsRollBack) {
        float turn = -atn::NormalizeAngle(newRotation.y - atn::NormalizeAngle((float)M_PI + mRollBackRotationY));
        atn::Vector3 newOffset = newPosition - target;
        newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
        float frames = SetConfig::instance_->GetCamera().mRotDelay / 10.0f;
        mRollTurnLimit += 1.0f / frames;
        if (mRollTurnLimit > (float)M_PI) {
            mRollTurnLimit = (float)M_PI;
        }
        if (atn::Abs(turn) > mRollTurnLimit) {
            if (turn >= 0.0f) {
                turn = mRollTurnLimit;
            } else {
                turn = -mRollTurnLimit;
            }
        }
        mRollVelocity = mRollBackSpeed * (turn * param->mRollSpeed);
        mRollAcceleration = 0.0f;
        newRotation.y += mRollVelocity;
        newOffset.Transform(atn::RotMatrix('y', newRotation.y));
        newPosition = newOffset + target;
        if (atn::Abs(turn) < 0.05f) {
            mIsRollBack = 0;
            mRollTurnLimit = 0.0f;
        }
    } else if (player->GetGuard() || player->GetGuardStance()) {
        float turn = -atn::NormalizeAngle(newRotation.y - atn::NormalizeAngle((float)M_PI + playerRotation.y));
        atn::Vector3 newOffset = newPosition - target;
        newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
        float frames = SetConfig::instance_->GetCamera().mRotDelay / 10.0f;
        mRollTurnLimit += 1.0f / frames;
        if (mRollTurnLimit > (float)M_PI) {
            mRollTurnLimit = (float)M_PI;
        }
        if (atn::Abs(turn) > mRollTurnLimit) {
            if (turn >= 0.0f) {
                turn = mRollTurnLimit;
            } else {
                turn = -mRollTurnLimit;
            }
        }
        mRollVelocity = turn * param->mAutoLockOnSpeed;
        mRollAcceleration = 0.0f;
        newRotation.y += mRollVelocity;
        // The game adds the same turn twice.
        newRotation.y += turn * param->mAutoLockOnSpeed;
        newOffset.Transform(atn::RotMatrix('y', newRotation.y));
        newPosition = newOffset + target;
    } else {
        float maxSpeed = 0.0375f;
        float unit = atn::math::DegreeToRadian(1.0f);
        float step = 0.1f;
        float playerSpeed = player->GetInertia();
        mPlayerSpeed += 0.2f * (playerSpeed - mPlayerSpeed);
        float speedRate = mPlayerSpeed - 0.5f;
        speedRate *= 1.0f / 0.6f;
        maxSpeed *= 0.5f * MAX(0.0f, MIN(1.0f, speedRate)) + 0.65f;
        if (playerSpeed < 0.2f) {
            maxSpeed = 0.0f;
        }
        float turn = -atn::NormalizeAngle(newRotation.y - atn::NormalizeAngle((float)M_PI + playerRotation.y));
        float dead = 1.0f;
        dead = 1.0f - dead;  // always 0, the subtraction is in 0x80380B78
        float range = 30.0f;
        if (mStickFrame >= 0 && mStickFrame <= 20) {
            maxSpeed *= 0.25f;
        }
        if (SetConfig::instance_) {
            maxSpeed *= SetConfig::instance_->GetCamera().mRollbackSpeed;
        }

        // Waits until the stick has kept its direction for a while.
        float x = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
        if (atn::Abs(x) <= 0.2f) {
            x = 0.0f;
        }
        float y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
        if (atn::Abs(y) <= 0.2f) {
            y = 0.0f;
        }
        atn::Vector2 stick(x, y);
        stick.Normalize();
        if (!HasTurned(stick, mStickHistory)) {
            mRollDelayRate += 1.0f / SetConfig::instance_->GetCamera().mRotDelay;
        } else {
            mRollDelayRate = 0.0f;
        }
        if (mRollDelayRate >= 1.0f) {
            mRollDelayRate = 1.0f;
        }
        maxSpeed *= mRollDelayRate;
        for (int i = 2; i > 0; i--) {
            mStickHistory[i] = mStickHistory[i - 1];
        }
        mStickHistory[0] = stick;

        if (atn::Abs(turn) < atn::math::DegreeToRadian(range * dead)) {
            turn = 0.0f;
        }
        if (atn::Abs(turn) > atn::math::DegreeToRadian(180.0f - range)) {
            turn = 0.0f;
        }
        if (atn::Abs(turn) > atn::Abs(mRollTurn)) {
            mRollTurn += 0.2f * (turn - mRollTurn);
        } else {
            mRollTurn += 0.4f * (turn - mRollTurn);
        }
        maxSpeed *= mRollTurn;
        if (atn::Abs(mRollVelocity) < atn::Abs(maxSpeed)) {
            if (maxSpeed >= 0.0f) {
                mRollAcceleration += step;
                if (mRollAcceleration > 1.0f) {
                    mRollAcceleration = 1.0f;
                }
                mRollVelocity += mRollAcceleration * unit;
                if (mRollVelocity > maxSpeed) {
                    mRollVelocity = maxSpeed;
                    mRollAcceleration = 0.0f;
                }
            } else {
                mRollAcceleration -= step;
                if (mRollAcceleration < -1.0f) {
                    mRollAcceleration = -1.0f;
                }
                mRollVelocity += mRollAcceleration * unit;
                if (mRollVelocity < maxSpeed) {
                    mRollVelocity = maxSpeed;
                    mRollAcceleration = 0.0f;
                }
            }
        } else {
            if (maxSpeed >= 0.0f) {
                mRollAcceleration -= step;
                if (mRollAcceleration < -1.0f) {
                    mRollAcceleration = -1.0f;
                }
                mRollVelocity += mRollAcceleration * unit;
                if (mRollVelocity < maxSpeed) {
                    mRollVelocity = maxSpeed;
                    mRollAcceleration = 0.0f;
                }
            } else {
                mRollAcceleration += step;
                if (mRollAcceleration > 1.0f) {
                    mRollAcceleration = 1.0f;
                }
                mRollVelocity += mRollAcceleration * unit;
                if (mRollVelocity > maxSpeed) {
                    mRollVelocity = maxSpeed;
                    mRollAcceleration = 0.0f;
                }
            }
        }
        if (mRollVelocity > atn::math::DegreeToRadian(4.5f)) {
            mRollVelocity = atn::math::DegreeToRadian(4.5f);
        }
        if (mRollVelocity < -atn::math::DegreeToRadian(4.5f)) {
            mRollVelocity = -atn::math::DegreeToRadian(4.5f);
        }
        atn::Vector3 newOffset = newPosition - target;
        newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
        newRotation.y += mRollVelocity;
        newOffset.Transform(atn::RotMatrix('y', newRotation.y));
        newPosition = newOffset + target;
    }
    if (0.0f != param->mOffsetRotY) {
        atn::Vector3 newOffset = newPosition - target;
        newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
        newRotation.y += param->mOffsetRotY;
        newOffset.Transform(atn::RotMatrix('y', newRotation.y));
        newPosition = newOffset + target;
    }

    // The player turns the camera.
    float x = 0.0f;
    float y = 0.0f;
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        x = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
        y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_Y, 0);
    }
    if (MP::Manager2::instance_ && player->GetActionMode() == CharaTask::ACTION_MODE_DEAD && player->IsControlEnd()) {
        x += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
        y += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    }
    if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        x -= 0.9f;
    } else if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        x += 0.9f;
    }
    const SetConfig::CameraConfig& config = SetConfig::instance_->GetCamera();
    if (config.IsFlag(2)) {
        x *= -1.0f;
    }
    if (config.IsFlag(1)) {
        y *= -1.0f;
    }
    float strength = atn::Abs(x);
    if (strength > 0.2f) {
        float sign = x > 0.0f ? 1.0f : -1.0f;
        float stickRate = sign * ((strength - 0.2f) / 0.8f);
        mStickRollSpeed += -stickRate * atn::math::DegreeToRadian(1.0f);
        mStickRollSpeed = MAX(-atn::math::DegreeToRadian(5.0f), MIN(atn::math::DegreeToRadian(5.0f), mStickRollSpeed));
        mStickRollSpeed *= atn::Abs(stickRate);
    } else {
        mStickRollSpeed *= 0.7f;
        if (atn::Abs(mStickRollSpeed) < atn::math::DegreeToRadian(0.01f)) {
            mStickRollSpeed = 0.0f;
        }
    }
    if (0.0f != mStickRollSpeed) {
        atn::Vector3 newOffset = newPosition - target;
        newOffset.Transform(atn::RotMatrix('y', -newRotation.y));
        newRotation.y += mStickRollSpeed;
        newOffset.Transform(atn::RotMatrix('y', newRotation.y));
        newPosition = newOffset + target;
    }
    strength = atn::Abs(y);
    if (strength > 0.2f) {
        float sign = y > 0.0f ? 1.0f : -1.0f;
        float stickRate = sign * ((strength - 0.2f) / 0.8f);
        mStickPitchSpeed += -stickRate * atn::math::DegreeToRadian(0.8f);
        mStickPitchSpeed = MAX(-atn::math::DegreeToRadian(4.0f),
                               MIN(atn::math::DegreeToRadian(4.0f), mStickPitchSpeed));
        mStickPitchSpeed *= atn::Abs(stickRate);
    } else {
        mStickPitchSpeed *= 0.6f;
        if (atn::Abs(mStickPitchSpeed) < atn::math::DegreeToRadian(0.01f)) {
            mStickPitchSpeed = 0.0f;
        }
    }
    mStickPitch += mStickPitchSpeed;
    float pitch = param->mPitch + mStickPitch;
    pitch = MAX(-atn::math::DegreeToRadian(25.0f), MIN(atn::math::DegreeToRadian(45.0f), pitch));
    if (player->GetInWater() || player->CheckFlag(CharaTask::CHARA_FLAG_SWIM)) {
        if (pitch < atn::math::DegreeToRadian(5.0f)) {
            pitch = MIN(atn::math::DegreeToRadian(5.0f), pitch + atn::math::DegreeToRadian(5.0f));
        }
    }
    mStickPitch = pitch - param->mPitch;

    // Walls between the target and the new position.
    offset = target - newPosition;
    if (offset.GetLength() > 0.00001f) {
        offset.Normalize();
    } else {
        newPosition.z += 1.0f;
        offset.Set(0.0f, 0.0f, -1.0f);
    }
    atn::ColliResult entry;
    if (mCollisionMode >= 1 && !player->GetGuard()) {
        atn::ColliResult wallEntry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, target, newPosition,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0) && !mSkipCollision) {
            if (!atn::ColliList::instance_->FindSegmentHit(&wallEntry, position, entry.mPosition,
                                                           atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                           atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                newPosition = entry.mPosition;
                atn::Vector3 move = target - newPosition;
                if (move.GetSquareLength() > 0.01f) {
                    newPosition += move.GetNormalize() * 0.1f;
                }
                offset = target - newPosition;
                length = offset.GetLength();
                offset.Normalize();
            }
        }
    } else if (atn::ColliList::instance_->FindSegmentHit(&entry, target, newPosition,
                                                         atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                         atn::ColliList::QUERY_NO_CHARA, 0, 0) && !mSkipCollision) {
        newPosition = entry.mPosition;
        atn::Vector3 move = target - newPosition;
        if (move.GetSquareLength() > 0.01f) {
            newPosition += move.GetNormalize() * 0.1f;
        }
    }

    offset = target - newPosition;
    newRotation = atn::GetRotationFromDirection(-offset);
    float newPitch = -(param->mPitch + mStickPitch);
    float pitchMove = newPitch - rotation.x;
    pitchMove *= param->mPitchSpeed;
    rotation.x += pitchMove;
    rotation.y = newRotation.y;
    rotation.z = newRotation.z;
    direction = atn::Vector3(0.0f, 0.0f, param->mLength);
    direction.Transform(atn::EulerMatrix(rotation));
    position = direction + target;

    // The camera moves with a special attack.
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        player->GetCtrlModeSub() == CharaTask::CTRL_SUB_THRUST) {
        atn::Vector3 move = mThrustOffset;
        move.Transform(atn::RotMatrix('y', mThrustRate * atn::math::DegreeToRadian(150.0f)));
        move += move * (0.5f * mThrustRate);
        move.y += -3.0f * mThrustRate;
        position = target + move * mThrustLengthRate;
    }
    mIdealPosition = position;

    if (mCollisionMode >= 1 && !player->GetGuard()) {
        // Moves a sphere from the target to the camera in eight steps.
        float stepLength = (center - position).GetLength() / 8.0f;
        atn::Vector3 spherePosition = center;
        atn::Vector3 move;
        int hitCount = 0;
        for (int i = 1; i <= 8; i++) {
            atn::Vector3 rest = position - spherePosition;
            if (atn::Abs(rest.GetSquareLength()) < FLT_EPSILON) {
                rest.Set(0.0f, 0.0f, 0.1f);
            }
            move = rest.GetNormalize() * stepLength;
            if (atn::ColliList::instance_->FindSphereHit(&entry, spherePosition, move, 3.5f,
                                                         atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                         atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                hitCount++;
                spherePosition.x = entry.mPosition.x;
                spherePosition.y = (spherePosition.y + entry.mPosition.y) / 2.0f;
                spherePosition.z = entry.mPosition.z;
            } else {
                spherePosition = entry.mPosition;
            }
        }
        position = spherePosition;
        if (mCollisionMode == 2) {
            int last = 7;
            mPositionHistory[0] = position;
            float smoothX = 0.0f;
            float smoothY = 0.0f;
            float smoothZ = 0.0f;
            for (int i = -2; i <= last + 2; i++) {
                int index = i;
                if (i < 0) {
                    index = 0;
                }
                if (i > last) {
                    index = last;
                }
                float weight = GetSplineWeight(1.0f, i);
                smoothX += weight * mPositionHistory[index].x;
                smoothY += weight * mPositionHistory[index].y;
                smoothZ += weight * mPositionHistory[index].z;
            }
            position.x = smoothX;
            position.y = smoothY;
            position.z = smoothZ;
        } else if (hitCount > 0) {
            mInterpCount = mInterpFrame;
            if ((position - oldPosition).GetSquareLength() > 0.00001f) {
                position = atn::Lerp(oldPosition, position, mInterpSpeed);
            }
        } else if (mInterpCount > 0) {
            mInterpCount--;
            if ((position - oldPosition).GetSquareLength() > 0.00001f) {
                position = atn::Lerp(oldPosition, position, 1.0f - (float)mInterpCount / (float)mInterpFrame);
            }
        }
        offset = target - position;
        newRotation = atn::GetRotationFromDirection(-offset);
        rotation.y = newRotation.y;
        rotation.z = newRotation.z;
    } else if (atn::ColliList::instance_->FindSegmentHit(&entry, target, position,
                                                         atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                         atn::ColliList::QUERY_NO_CHARA, 0, 0) && !mSkipCollision) {
        atn::Vector3 hitOffset = target - entry.mPosition;
        if (hitOffset.GetSquareLength() > 0.0001f) {
            position = entry.mPosition;
            position += (target - position).GetNormalize() * 0.1f;
            mInterpCount = mInterpFrame;
            if ((position - oldPosition).GetSquareLength() > 0.00001f) {
                position = atn::Lerp(oldPosition, position, mInterpSpeed);
            }
        }
        if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 3.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            position = entry.mPosition;
        }
    } else if (mInterpCount > 0) {
        mInterpCount--;
        if ((position - oldPosition).GetSquareLength() > 0.00001f) {
            position = atn::Lerp(oldPosition, position, 1.0f - (float)mInterpCount / (float)mInterpFrame);
        }
    }

    length = (target - position).GetLength();
    float sideRate = length / param->mLength;
    sideRate = MIN(sideRate, 1.0f);
    float side = cosf(rotation.y);
    target.x += side * (param->mOffsetX * sideRate);
    sideRate = length / param->mLength;
    sideRate = MIN(sideRate, 1.0f);
    side = sinf(rotation.y);
    target.z += side * (-param->mOffsetX * sideRate);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.SetUpVector(up);
    mCamera.CalcMatrix();
    ApplyEffects();
    mChaseModeChanged = 0;
}

// 0x80382A1C
void GameCamera::UpdateChaseRear(const CharaTask* player) {
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mBaseTarget;
    atn::Vector3 direction = target - position;
    float length = direction.GetLength();
    float angle = mCamera.GetAngleOfView();
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(-direction);
    atn::Vector3 up(0.0f, 1.0f, 0.0f);
    angle += (mChaseRearParam.mAngleOfView - angle) * mChaseRearParam.mZoomSpeed;

    const atn::Vector3& playerPosition = player->GetControlPosition();
    atn::Vector3 playerRotation = player->GetRotation();
    target = playerPosition;
    target.y += mChaseRearParam.mOffsetY;
    mBaseTarget = target;
    if (mChaseModeChanged) {
        rotation.y = playerRotation.y;
    }
    float pitch = -mChaseRearParam.mPitch;
    if (TownTask::GetInstance()) {
        atn::Vector3 offset = playerPosition - TownTask::GetInstance()->GetBlockCenter(3, 2);
        offset.y = 0.0f;
        if (playerPosition.y < 30.0f && offset.GetSquareLength() < 350.0f * 350.0f) {
            pitch *= 0.25f;
        }
    }

    // Turns towards the back of the player.
    atn::Vector3 newRotation(pitch, rotation.y, 0.0f);
    atn::Vector3 offset(0.0f, 0.0f, mChaseRearParam.mLength);
    offset.Transform(atn::EulerMatrix(newRotation));
    atn::Vector3 newPosition;
    newPosition = offset + target;
    float turn = -atn::NormalizeAngle(newRotation.y - atn::NormalizeAngle(playerRotation.y));
    atn::Vector3 newOffset = newPosition - target;
    newOffset.Transform(atn::RotMatrixY(-newRotation.y));
    newRotation.y += turn * mChaseRearParam.mAutoRollSpeed;
    newOffset.Transform(atn::RotMatrixY(newRotation.y));
    newPosition = newOffset + target;

    offset = target - newPosition;
    // The length and the unit vector are not used, both are set again below.
    length = offset.GetLength();
    offset.Normalize();
    atn::ColliResult entry;
    offset = target - newPosition;
    newRotation = atn::GetRotationFromDirection(-offset);
    float pitchMove = pitch - rotation.x;
    rotation.x += pitchMove;
    rotation.y = newRotation.y;
    rotation.z = newRotation.z;
    direction = atn::Vector3(0.0f, 0.0f, mChaseRearParam.mLength);
    direction.Transform(atn::EulerMatrix(rotation));
    position = direction + target;

    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, target, position,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        atn::Vector3 hitOffset = target - entry.mPosition;
        if (hitOffset.GetSquareLength() > 0.0001f) {
            position = entry.mPosition;
            position += (target - position).GetNormalize() * 0.1f;
            mInterpCount = 10;
            if ((position - mCamera.GetPosition()).GetSquareLength() > 0.00001f && !mChaseModeChanged) {
                position = atn::Lerp(mCamera.GetPosition(), position, 0.25f);
            }
        }
    } else if (mInterpCount > 0) {
        mInterpCount--;
        if ((position - mCamera.GetPosition()).GetSquareLength() > 0.00001f) {
            position = atn::Lerp(mCamera.GetPosition(), position, 1.0f - mInterpCount / 10.0f);
        }
    }
    if (atn::ColliList::GetInstance()->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 3.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mPosition;
    }

    length = (target - position).GetLength();
    target.x += mChaseRearParam.mOffsetX * (length / mChaseRearParam.mLength) * cosf(rotation.y);
    target.z += -mChaseRearParam.mOffsetX * (length / mChaseRearParam.mLength) * sinf(rotation.y);
    if ((target - position).GetLengthXZ() < 1.0f) {
        if (offset.GetLength() > 0.1f) {
            position -= offset.GetNormalize();
        } else {
            position.z += 1.0f;
        }
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.SetUpVector(up);
    mCamera.CalcMatrix();
    ApplyEffects();
    mChaseModeChanged = 0;
}

// 0x803830A8
void GameCamera::UpdateControl(const CharaTask* player) {
    if (++mModeFrame < 15) {
        return;
    }
    if (mIsTurning) {
        if (mTurnFrame < 6) {
            mTurnFrame++;
            float rate = mTurnFrame / 6.0f;
            mCamera.SetTarget(atn::Lerp(mTurnStartTarget, mTurnTarget, rate));
            mCamera.SetAngleOfView(atn::Lerp(mTurnStartAngleOfView, 0.5f * mControlParam.mAngleOfView, rate));
        }
    } else {
        atn::Vector3 position = mCamera.GetPosition();
        atn::Vector3 target = mCamera.GetTarget();
        atn::Vector3 up = mCamera.GetUpVector();
        atn::Vector3 direction = mCamera.GetDirection();
        atn::Vector3 side = direction.Cross(up);
        atn::Vector3 backupDirection = mBackupParam.mTarget - mBackupParam.mPosition;  // not used
        backupDirection.Normalize();
        if (side.GetSquareLength() < 0.01f) {
            side.Set(0.0f, 0.0f, 1.0f);
        }

        float stick = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
        if (atn::Abs(stick) > 0.2f) {
            float stickRate = (stick - (stick > 0.0f ? 0.2f : -0.2f)) / 0.8f;
            stickRate *= atn::Abs(stickRate);
            atn::Matrix3x4 matrix = atn::RotMatrix(up, -stickRate * mControlParam.mMoveSpeed);
            target = matrix * (target - position) + position;
        }
        stick = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
        if (atn::Abs(stick) > 0.2f) {
            float stickRate = (stick - (stick > 0.0f ? 0.2f : -0.2f)) / 0.8f;
            stickRate *= atn::Abs(stickRate);
            atn::Matrix3x4 matrix = atn::RotMatrix(side, stickRate * mControlParam.mMoveSpeed);
            target = matrix * (target - position) + position;
        }

        // Not further up or down than this.
        direction = target - position;
        direction.Normalize();
        if (atn::Abs(direction.y) > 0.9f) {
            position = mCamera.GetPosition();
            target = mCamera.GetTarget();
            direction = mCamera.GetDirection();
        }

        atn::Vector3 playerPosition = player->GetPosition();
        atn::Vector3 playerRotation = player->GetRotation();
        atn::Vector3 offset(0.0f, mControlParam.mOffsetY, 0.0f);
        offset.Transform(atn::RotMatrix('y', playerRotation.y));
        playerPosition += offset;
        position = playerPosition;
        target = direction * mControlParam.mLength + position;
        mCamera.SetPosition(position);
        mCamera.SetTarget(target);
    }
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
}

// 0x8038378C
void GameCamera::UpdateHide(const CharaTask* player) {
    if (Config::instance_->GetPlayerConfig().mAlwaysBirdview) {
        UpdateAlwaysBirdView(player);
        return;
    }

    atn::Vector3 normal = player->mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    normal.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(normal);
    rotation.x += mHideParam.mPitch;

    // The side offset depends on the place between the two ends of the cover.
    float side = 0.0f;
    unsigned int flags = player->mHideFlags;
    float length = (player->mHideStart - player->mHideEnd).GetLength();
    float length0 = (player->GetPosition() - player->mHideStart).GetLength();
    float length1 = (player->GetPosition() - player->mHideEnd).GetLength();
    float sideRate = MIN(1.0f, length0 / length);
    if ((flags & GameScene::HideWall::FLAG_START_EDGE) == GameScene::HideWall::FLAG_START_EDGE) {
        if ((flags & GameScene::HideWall::FLAG_END_EDGE) == GameScene::HideWall::FLAG_END_EDGE) {
            side = atn::Lerp(-mHideParam.mOffsetX, mHideParam.mOffsetX, sideRate);
        } else {
            side = atn::Lerp(-mHideParam.mOffsetX, 0.0f, sideRate);
        }
    } else if ((flags & GameScene::HideWall::FLAG_END_EDGE) == GameScene::HideWall::FLAG_END_EDGE) {
        side = atn::Lerp(0.0f, mHideParam.mOffsetX, sideRate);
    }

    float height = mHideParam.mOffsetY;
    if (player->GetHideLow()) {
        height -= mHideParam.mCrouchOffset;
    }
    atn::Vector3 target = player->GetPosition();
    target.y += height;
    mBaseTarget = target;
    target.x += side * cosf(rotation.y);
    target.z += -side * sinf(rotation.y);
    atn::Vector3 position(0.0f, 0.0f, 1.0f);
    position.Transform(atn::EulerMatrix(rotation));
    position *= -mHideParam.mLength;
    position += target;

    atn::Vector3 direction = target - position;
    float heightDiff = direction.y;
    direction.y = 0.0f;
    float distance = direction.GetLength();
    direction.Normalize();
    atn::Vector3 front = mCamera.GetDirection();
    front.y = 0.0f;
    front.Normalize();
    direction += front * 3.0f;
    direction.Normalize();
    direction *= -distance;
    direction.y = -heightDiff;
    position = target + direction;

    float angle = mHideParam.mAngleOfView;
    CheckCollision(player, mHideParam, position, target);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 1);
}

// 0x80383F7C
void GameCamera::TurnTarget(float& speed, atn::Vector3& target, const atn::Vector3& center, const atn::Vector3& axis,
                            const Param& param, int slow, float stick, float rate) {
    if (atn::Abs(stick) > 0.2f) {
        float targetSpeed = (stick - (stick > 0.0f ? 0.2f : -0.2f)) / 0.8f;
        targetSpeed *= rate;
        targetSpeed *= slow ? 0.5f : 1.0f;
        targetSpeed = targetSpeed * param.mMoveSpeed * 1.2f;
        speed += 0.15f * targetSpeed;
        speed = MIN(atn::Abs(targetSpeed), MAX(-atn::Abs(targetSpeed), speed));
        atn::Matrix3x4 matrix = atn::RotMatrix(axis, speed);
        target = matrix * (target - center) + center;
        if (speed > 0.0f) {
            speed = MAX(0.0f, speed - 0.01f * param.mMoveSpeed);
        } else if (speed < 0.0f) {
            speed = MIN(0.0f, speed + 0.01f * param.mMoveSpeed);
        }
    } else {
        speed = 0.0f;
    }
}

// 0x80384188
void GameCamera::UpdateShoot(const CharaTask* player) {
    if (++mModeFrame < 0) {
        return;
    }
    if (mTurnOnly || player->GetCtrlMode() == CharaTask::CONTROL_MODE_LOCK) {
        if (mIsTurning) {
            UpdateTurn(mShootParam);
        }
        return;
    }

    int zoom = 0;
    if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_LOOK) &&
        !Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_LOOK)) {
        zoom = 1;
    }
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 up = mCamera.GetUpVector();
    atn::Vector3 direction = mCamera.GetDirection();
    atn::Vector3 side = direction.Cross(up);
    atn::Vector3 backupDirection = mBackupParam.mTarget - mBackupParam.mPosition;  // not used
    atn::Vector3 aimRotation = atn::GetRotationFromDirection(player->GetAimDirection());  // not used
    backupDirection.Normalize();
    if (side.GetSquareLength() < 0.01f) {
        side.Set(0.0f, 0.0f, 1.0f);
    }

    float x = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        x += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
    }
    const SetConfig::CameraConfig& configX = SetConfig::instance_->GetCamera();
    if (configX.IsReverseX()) {
        x *= -1.0f;
    }
    if (SetConfig::GetInstance()) {
        x *= 1.0f + 0.3f * (configX.mCameraRotSpeed - 1.0f);
    }
    x = MIN(1.0f, MAX(-1.0f, x));
    float y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        y += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_Y, 0);
    }
    const SetConfig::CameraConfig& configY = SetConfig::instance_->GetCamera();
    if (configY.IsReverseY()) {
        y *= -1.0f;
    }
    if (SetConfig::GetInstance()) {
        y *= 1.0f + 0.3f * (configY.mCameraRotSpeed - 1.0f);
    }
    y = MIN(1.0f, MAX(-1.0f, y));
    float rate = x * x + y * y;
    // The game gives the parameters of the crouching here, not mShootParam.
    TurnTarget(mAimSpeedX, target, position, -up, mCrouchParam, zoom, x, rate);
    TurnTarget(mAimSpeedY, target, position, side, mCrouchParam, zoom, y, rate);

    // Turns to the target that the player aims at.
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHANT && BattleTask::instance_ &&
        Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_LOOK)) {
        mTurnChara = BattleTask::instance_->FindAimTarget(player, position, direction, 1, 1000000.0f,
                                                          0.3f * (float)M_PI);
        if (mTurnChara) {
            mTurnTarget = (mTurnChara->GetColliCapsule()->GetStart() + mTurnChara->GetColliCapsule()->GetEnd()) * 0.5f;
            mTurnCharaRate = 0.0f;
        }
    }
    if (mTurnChara) {
        mTurnCharaRate += 0.1f;
        target = atn::Lerp(target, mTurnTarget, MIN(1.0f, mTurnCharaRate));
        if (mTurnCharaRate > 1.0f) {
            mTurnChara = 0;
        }
    }

    direction = target - position;
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    float limit = atn::math::DegreeToRadian(70.0f);
    if (atn::Abs(rotation.x) > limit) {
        rotation.x = rotation.x > 0.0f ? limit : -limit;
        direction.Set(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::EulerMatrix(rotation));
        target = direction * mCamera.GetLength();
    }

    float offsetX = mAimOffsetX;
    float offsetY = mAimOffsetY;
    atn::Vector3 center;
    center = mHipsPosition;
    atn::Vector3 offset(offsetX, offsetY, mShootParam.mOffsetZ);
    float step = -2.0f;
    if (GameTask::instance_ && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN)) {
        step = 2.0f;
    }
    mAimOffsetZAdd += step;
    mAimOffsetZAdd = MIN(MAX(0.0f, mAimOffsetZAdd), 10.0f);
    offset.z += mAimOffsetZAdd;
    offset.Transform(atn::EulerMatrix(rotation));
    position = center + offset;
    target = direction * mShootParam.mLength + position;

    // Room beside the character.
    atn::ColliResult entry;
    atn::Vector3 start;
    start = center;
    start.y += offsetY;
    atn::Vector3 sideOffset(offsetX > 0.0f ? 3.0f + offsetX : offsetX - 3.0f, 0.0f, 0.0f);
    sideOffset.Transform(atn::RotMatrix('y', rotation.y));
    atn::Vector3 end = start + sideOffset;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        float length = MAX(0.01f, (entry.mContact - start).GetLength() - 3.0f);
        offset.Set(offsetX > 0.0f ? length : -length, offsetY,
                   (mShootParam.mOffsetZ + mAimOffsetZAdd) * atn::Abs(length / offsetX));
        offset.Transform(atn::EulerMatrix(rotation));
        position = center + offset;
        target = direction * mShootParam.mLength + position;
    }

    // Room behind the character.
    atn::Vector3 horizontal(direction.x, 0.0f, direction.z);
    if (horizontal.GetSquareLength() > 0.00001f) {
        horizontal.Normalize();
        atn::Line line;
        line.mOrigin = position;
        line.mDirection = horizontal;
        atn::Vector3 nearest;
        atn::GetSquareDistance(center, line, &nearest);
        start = nearest;
        end = position;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            position = entry.mContact + entry.mNormal;
            target = direction * mShootParam.mLength + position;
        }
        if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 2.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            position = entry.mPosition;
            target = direction * mShootParam.mLength + position;
        }
    }

    start = direction * -(mShootParam.mOffsetZ + mAimOffsetZAdd) + position;
    end = position;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mContact + entry.mNormal;
        target = direction * mShootParam.mLength + position;
    }
    if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 3.0f,
                                                 atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliList::QUERY_NO_CHARA,
                                                 0, 0)) {
        position = entry.mPosition;
        target = direction * mShootParam.mLength + position;
    }

    // Keeps the head of the character out of the line of sight.
    if (player->mNeckNodeNo >= 0) {
        atn::Vector3 oldPosition;
        atn::Segment segment;
        oldPosition = position;
        segment.mStart = position;
        segment.mEnd = target;
        atn::Sphere head;
        head.mCenter = player->GetModel()->GetNodeMatrix(player->mNeckNodeNo)->GetTranslation();
        head.mRadius = 2.1f;
        if (atn::IsOverlap(segment, head)) {
            atn::Vector3 front = head.mCenter + player->GetDirection() * head.mRadius;
            atn::Vector3 move = front - position;
            float length = move.GetLength();
            if (length > 0.0001f) {
                move.Normalize();
                // BUG: position has not moved yet, the segment has no length.
                if (!atn::ColliList::instance_->FindSegmentHit(0, oldPosition, position,
                                                               atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                               atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    position += direction * length * direction.Dot(move);
                    target = direction * mShootParam.mLength + position;
                }
            }
        }
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);

    float angle = mCamera.GetAngleOfView();
    if (zoom) {
        angle -= 0.1f * mShootParam.mAngleOfView;
        if (angle < 0.6f * mShootParam.mAngleOfView) {
            angle = 0.6f * mShootParam.mAngleOfView;
        }
    } else {
        angle += 0.1f * mShootParam.mAngleOfView;
        if (angle > mShootParam.mAngleOfView) {
            angle = mShootParam.mAngleOfView;
        }
    }
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
}

// 0x80385B48
void GameCamera::UpdateCrouch(const CharaTask* player) {
    if (++mModeFrame < 0) {
        return;
    }
    if (mTurnOnly || player->GetCtrlMode() == CharaTask::CONTROL_MODE_LOCK) {
        if (mIsTurning) {
            UpdateTurn(mCrouchParam);
        }
        return;
    }

    int zoom = 0;
    if (Config::instance_->GetKeyInput().On(CharaPadData::ACTION_LOOK) &&
        !Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_LOOK)) {
        zoom = 1;
    }
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 up = mCamera.GetUpVector();
    atn::Vector3 direction = mCamera.GetDirection();
    atn::Vector3 side = direction.Cross(up);
    atn::Vector3 backupDirection = mBackupParam.mTarget - mBackupParam.mPosition;  // not used
    backupDirection.Normalize();
    if (side.GetSquareLength() < 0.01f) {
        side.Set(0.0f, 0.0f, 1.0f);
    }

    float x = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        x += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
    }
    const SetConfig::CameraConfig& configX = SetConfig::instance_->GetCamera();
    if (configX.IsReverseX()) {
        x *= -1.0f;
    }
    if (SetConfig::GetInstance()) {
        x *= 1.0f + 0.3f * (configX.mCameraRotSpeed - 1.0f);
    }
    x = MIN(1.0f, MAX(-1.0f, x));
    float y = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        y += atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_Y, 0);
    }
    const SetConfig::CameraConfig& configY = SetConfig::instance_->GetCamera();
    if (configY.IsReverseY()) {
        y *= -1.0f;
    }
    if (SetConfig::GetInstance()) {
        y *= 1.0f + 0.3f * (configY.mCameraRotSpeed - 1.0f);
    }
    y = MIN(1.0f, MAX(-1.0f, y));

    int disabled = 0;
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
        switch (player->GetCtrlModeSub()) {
            case CharaTask::CTRL_SUB_MAGIC:
                if (player->GetControl() && static_cast<chr::ControlMagic*>(player->GetControl())->IsMagicStarted()) {
                    disabled = 1;
                }
                break;
            case CharaTask::CTRL_SUB_MAGIC_END:
                disabled = 1;
                break;
        }
    }
    if (disabled) {
        y = x = 0.0f;
        zoom = 0;
    }
    float rate = x * x + y * y;
    TurnTarget(mAimSpeedX, target, position, -up, mCrouchParam, zoom, x, rate);
    TurnTarget(mAimSpeedY, target, position, side, mCrouchParam, zoom, y, rate);

    // Turns to the target that the player aims at.
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHANT && BattleTask::instance_ &&
        Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_LOOK)) {
        mTurnChara = BattleTask::instance_->FindAimTarget(player, position, direction, 1, 1000000.0f,
                                                          0.3f * (float)M_PI);
        if (mTurnChara) {
            mTurnTarget = (mTurnChara->GetColliCapsule()->GetStart() + mTurnChara->GetColliCapsule()->GetEnd()) * 0.5f;
            mTurnCharaRate = 0.0f;
        }
    }
    if (mTurnChara) {
        mTurnCharaRate += 0.1f;
        target = atn::Lerp(target, mTurnTarget, MIN(1.0f, mTurnCharaRate));
        if (mTurnCharaRate > 1.0f) {
            mTurnChara = 0;
        }
    }

    direction = target - position;
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    float limit = atn::math::DegreeToRadian(70.0f);
    if (atn::Abs(rotation.x) > limit) {
        rotation.x = rotation.x > 0.0f ? limit : -limit;
        direction.Set(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::EulerMatrix(rotation));
        target = direction * mCamera.GetLength();
    }

    const atn::Vector3& center = player->GetPosition();
    float offsetX = mAimOffsetX;
    float offsetY = mAimOffsetY;
    if (player->GetCrouch() && player->mArmsNo >= 0) {
        offsetY -= mCrouchParam.mCrouchOffset;
    }
    atn::Vector3 offset(offsetX, offsetY, mAimOffsetZ);
    float step = -2.0f;
    if (GameTask::instance_ && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN)) {
        step = 2.0f;
    }
    mAimOffsetZAdd += step;
    mAimOffsetZAdd = MIN(MAX(0.0f, mAimOffsetZAdd), 10.0f);
    offset.z += mAimOffsetZAdd;
    offset.Transform(atn::EulerMatrix(0.5f * rotation.x, player->GetRotation().y, 0.0f));
    position = center + offset;
    target = direction * mCrouchParam.mLength + position;

    // Room beside the character.
    atn::ColliResult entry;
    atn::Vector3 start;
    start = center;
    start.y += offsetY;
    atn::Vector3 sideOffset(offsetX > 0.0f ? 3.0f + offsetX : offsetX - 3.0f, 0.0f, 0.0f);
    sideOffset.Transform(atn::RotMatrix('y', player->GetRotation().y));
    atn::Vector3 end = start + sideOffset;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        float length = MAX(0.01f, (entry.mContact - start).GetLength() - 3.0f);
        offset.Set(offsetX > 0.0f ? length : -length, offsetY,
                   (mAimOffsetZ + mAimOffsetZAdd) * atn::Abs(length / offsetX));
        offset.Transform(atn::EulerMatrix(0.5f * rotation.x, player->GetRotation().y, 0.0f));
        position = center + offset;
        target = direction * mCrouchParam.mLength + position;
    }

    // Room behind the character.
    atn::Vector3 horizontal(direction.x, 0.0f, direction.z);
    if (horizontal.GetSquareLength() > 0.00001f) {
        horizontal.Normalize();
        atn::Line line;
        line.mOrigin = position;
        line.mDirection = horizontal;
        atn::Vector3 nearest;
        atn::GetSquareDistance(center, line, &nearest);
        start = nearest;
        end = position;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            position = entry.mContact + entry.mNormal;
            target = direction * mCrouchParam.mLength + position;
        }
        if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 2.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            position = entry.mPosition;
            target = direction * mCrouchParam.mLength + position;
        }
    }

    start = position;
    end = direction * -(mAimOffsetZ + mAimOffsetZAdd) + position;
    atn::Vector3 back = end;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        back = entry.mContact + entry.mNormal;
    }
    start = back;
    end = position;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mContact + entry.mNormal;
        target = direction * mCrouchParam.mLength + position;
    }
    if (atn::ColliList::instance_->FindSphereHit(&entry, position, atn::constant::VEC3_ZERO, 3.0f,
                                                 atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliList::QUERY_NO_CHARA,
                                                 0, 0)) {
        position = entry.mPosition;
        target = direction * mCrouchParam.mLength + position;
    }

    // Keeps the head of the character out of the line of sight.
    if (player->mNeckNodeNo >= 0) {
        atn::Segment segment;
        segment.mStart = position;
        segment.mEnd = target;
        atn::Sphere head;
        head.mCenter = player->GetModel()->GetNodeMatrix(player->mNeckNodeNo)->GetTranslation();
        head.mRadius = 2.1f;
        if (atn::IsOverlap(segment, head)) {
            atn::Vector3 front = head.mCenter + player->GetDirection() * head.mRadius;
            atn::Vector3 move = front - position;
            float length = move.GetLength();
            if (length > 0.0001f) {
                move.Normalize();
                start = position;
                end = start + direction * (3.0f + length) * direction.Dot(move);
                if (player->mArmsNo >= 0 ||
                    !atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                               atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                               atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    position += direction * length * direction.Dot(move);
                    target = direction * mCrouchParam.mLength + position;
                }
            }
        }
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);

    float angle = mCamera.GetAngleOfView();
    float maxAngle = !player->GetCrouch() ? atn::math::DegreeToRadian(60.0f) : mCrouchParam.mAngleOfView;
    if (zoom) {
        angle -= 0.1f * maxAngle;
        if (angle < 0.6f * maxAngle) {
            angle = 0.6f * maxAngle;
        }
    } else {
        angle += 0.1f * maxAngle;
        if (angle > maxAngle) {
            angle = maxAngle;
        }
    }
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
}

// 0x80387548
void GameCamera::UpdateChant(const CharaTask* player) {
    if (Config::instance_->GetPlayerConfig().mDefaultCameraInChant &&
        Config::instance_->GetKeyInput().On(CharaPadData::ACTION_GUARD)) {
        UpdateDefault(player);
        return;
    }
    mModeFrame++;
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 up = mCamera.GetUpVector();
    atn::Vector3 aim = player->GetSkillTargetPosition();
    if (!Config::Order()->mFloatInChant) {
        aim = (player->GetSkillTargetPosition() + player->GetPosition()) * 0.5f;
    }
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE_ATTACK) {
        aim += player->GetDirection() * 10.0f;
    }
    target += (aim - target) * mChantParam.mMoveSpeed;
    atn::Vector3 direction = target - player->GetPosition();
    direction.Normalize();
    position = player->GetPosition() + direction * mChantParam.mOffsetZ;
    position.y += mChantParam.mOffsetY;
    position += direction.Cross(up) * mChantParam.mOffsetX;
    CheckChantCollision(player, mChantParam, position, target, player->GetPosition());
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
}

// 0x80387910
void GameCamera::UpdateBirdView(const CharaTask* player) {
    Param param = mBirdViewParam;
    if (mBirdViewParamChange.IsActive()) {
        mBirdViewParamChange.Update();
        param.Lerp(mBirdViewParam, mBirdViewParamChange.mParam, mBirdViewParamChange.mRate);
        if (atn::Abs(mBirdViewParamChange.mRate) < FLT_EPSILON) {
            mBirdViewParamChange.End();
        }
    }
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 direction = target - position;
    atn::Vector3 horizontal = direction;
    horizontal.y = 0.0f;
    if (atn::Abs(horizontal.GetSquareLength()) < FLT_EPSILON) {
        horizontal.Set(0.0f, 0.0f, 1.0f);
    } else {
        horizontal.Normalize();
    }
    float length = direction.GetLength();
    float angle = mCamera.GetAngleOfView();
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(-direction);
    const atn::Vector3& base = mBirdViewTarget;
    rotation.y = mBirdViewRotationY;
    float pitchMove = -param.mPitch - rotation.x;
    rotation.x += pitchMove;
    position.y -= length * sinf(pitchMove);

    atn::Vector3 offset = base - position;
    float distance = offset.GetLength();
    float move = param.mLength - distance;
    move *= param.mMoveSpeed;
    distance += move;
    target = base;
    mBaseTarget = target;
    direction.Set(0.0f, 0.0f, -distance);
    direction.Transform(atn::EulerMatrix(-rotation));
    position = target + direction;
    angle += (param.mAngleOfView - angle) * param.mZoomSpeed;
    CheckBirdViewCollision(player, param, position, target, target);

    // Keeps the target in front of the camera.
    atn::Vector3 front(0.0f, 0.0f, 1.0f);
    front.Transform(atn::RotMatrixY(-mBirdViewRotationY));
    atn::Vector3 toTarget = target - position;
    if (toTarget.GetLengthXZ() < 0.01f) {
        target += front * 0.02f;
    } else {
        toTarget.y = 0.0f;
        toTarget.Normalize();
        if (toTarget.Dot(front) < 0.0f) {
            atn::Vector3 newTarget = position;
            newTarget.y = target.y;
            newTarget += front * 0.02f;
            target = newTarget;
        }
    }
    direction = target - position;
    direction.y = 0.0f;
    // BUG: direction was meant, horizontal is never 0 here.
    if (atn::Abs(horizontal.GetSquareLength()) < FLT_EPSILON) {
        target.z += 0.1f;
    }

    length = (target - position).GetLength();
    if (length > 0.1f) {
        length = atn::Lerp(mCamera.GetLength(), length, 0.4f);
        float x = atn::GetRotationFromDirection(mCamera.GetDirection()).x;
        atn::Vector3 newRotation = atn::GetRotationFromDirection(target - position);
        newRotation.x = atn::Lerp(x, newRotation.x, 0.4f);
        direction = atn::Vector3(0.0f, 0.0f, 1.0f).GetTransformed(atn::EulerMatrix(newRotation));
        position = target - direction * length;
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
}

// 0x80387DE4
void GameCamera::UpdateAlwaysBirdView(const CharaTask* player) {
    atn::Vector3 position = GetBirdViewCenter(mBirdViewTarget);
    float radius = Config::instance_->GetCameraRadius();

    if (mIsRollBack) {
        float turn = -atn::NormalizeAngle(GetBirdViewRotationY() - atn::NormalizeAngle(-mRollBackRotationY));
        mRollVelocity = 0.3f * turn;
        mBirdViewRotationY = atn::NormalizeAngle(GetBirdViewRotationY() + mRollVelocity);
        if (atn::Abs(turn) < 0.05f) {
            mIsRollBack = 0;
        }
    }
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        float stick = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
        float strength = atn::Abs(stick);
        if (strength > 0.2f) {
            float sign = stick > 0.0f ? 1.0f : -1.0f;
            float stickRate = sign * ((strength - 0.2f) / 0.8f);
            mStickRollSpeed += -stickRate * atn::math::DegreeToRadian(1.0f);
            mStickRollSpeed = MAX(-atn::math::DegreeToRadian(5.0f),
                                  MIN(atn::math::DegreeToRadian(5.0f), mStickRollSpeed));
            mStickRollSpeed *= atn::Abs(stickRate);
        } else {
            mStickRollSpeed *= 0.7f;
            if (atn::Abs(mStickRollSpeed) < atn::math::DegreeToRadian(0.01f)) {
                mStickRollSpeed = 0.0f;
            }
        }
        if (0.0f != mStickRollSpeed) {
            mBirdViewRotationY = atn::NormalizeAngle(GetBirdViewRotationY() + mStickRollSpeed);
        }
    }

    if (!HasCeiling()) {
        mBirdViewTarget = player->GetPosition();
    } else {
        atn::ColliResult entry;
        int floor = GetFloor(player->GetPosition());
        unsigned int mask = atn::ColliList::QUERY_ONLY_BIRD_VIEW;
        atn::Vector3 move = player->GetPosition() - mBirdViewTarget;
        if (move.GetLength() > 20.0f) {
            mBirdViewTarget = player->GetPosition();
            move.Set(0.0f, 0.0f, 0.0f);
        }
        move.y = 0.5f * -radius;
        if (atn::ColliList::instance_->FindSphereHit(&entry, position, move, radius, mask, 0, floor)) {
            atn::Vector3 hitMove = entry.mPosition - position;
            if ((entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND) {
                hitMove.y = 0.0f;
            }
            mBirdViewTarget += hitMove;
        } else {
            move.y = 0.0f;
            mBirdViewTarget += move;
        }
        atn::Vector3 start = mBirdViewTarget;
        atn::Vector3 end = mBirdViewTarget;
        start.y += 10.0f + radius;
        end.y -= 5.0f;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, floor)) {
            mBirdViewTarget.y = entry.mPosition.y;
        }
        mUnk8B0 = mBirdViewTarget;
    }
    UpdateBirdView(player);
}

// 0x803884B8
void GameCamera::UpdateWallUp(const CharaTask* player) {
    mModeFrame++;
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 up = mCamera.GetUpVector();
    atn::Vector3 offset(0.0f, 0.0f, 0.0f);
    atn::Vector3 front(0.0f, 0.0f, 1.0f);
    front.Transform(atn::RotMatrix('y', player->GetRotation().y));
    float offsetX = mWallUpParam.mOffsetX;
    float offsetY = mWallUpParam.mOffsetY;
    float offsetZ = mWallUpParam.mOffsetZ;
    float speed = mChantParam.mMoveSpeed;  // not that of mWallUpParam
    switch (player->GetCtrlModeSub()) {
        case CharaTask::CTRL_SUB_WALL_UP:
            front = -front;
            offset = (player->GetProgramAction().mTarget - mSavedTarget) * 0.3f;
            break;
        case CharaTask::CTRL_SUB_WALL_SLASH: {
            offsetX *= 1.0f - MIN(0.9f, 2.5f * player->GetModel()->GetMotionFrame(0) /
                                            player->GetModel()->GetMotionEndFrame(0));
            float height = atn::Lerp(offsetY, 50.0f, MIN(1.0f, player->GetModel()->GetMotionFrame(0) / 10.0f));
            offsetY = height * (1.0f + MIN(0.5f, 2.0f * MAX(0.0f, player->GetModel()->GetMotionFrame(0) - 10.0f) /
                                                     (player->GetModel()->GetMotionEndFrame(0) - 10.0f)));
            offsetZ *= 1.0f - MIN(0.9f, 2.5f * player->GetModel()->GetMotionFrame(0) /
                                            player->GetModel()->GetMotionEndFrame(0));
            speed = 1.0f;
            break;
        }
        case CharaTask::CTRL_SUB_WALL_DOWN:
            offsetZ *= 1.0f - MIN(0.9f, 2.0f * player->GetModel()->GetMotionFrame(0) /
                                            player->GetModel()->GetMotionEndFrame(0));
            speed = 0.3f;
            break;
    }
    atn::Vector3 aim = player->GetControlPosition() + front * offsetZ + offset;
    target += (aim - target) * speed;
    position = player->GetControlPosition();
    position.y += offsetY;
    position += front.Cross(up) * offsetX;
    CheckCollision(player, mChantParam, position, target);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_WALL_SLASH_LOW) && player->GetPosition().y > 90.0f) {
        mCamera.SetAngleOfView(atn::Lerp(mCamera.GetAngleOfView(), atn::math::DegreeToRadian(50.0f), 0.4f));
    } else {
        mCamera.SetAngleOfView(mWallUpParam.mAngleOfView);
    }
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
}

// 0x80388A88
void GameCamera::UpdateFix(const CharaTask* player) {
    atn::Vector3 position(mFixParam.mOffsetX, mFixParam.mOffsetY, mFixParam.mOffsetZ);
    mCamera.SetPosition(position);
    atn::Vector3 target = player->GetControlPosition() + atn::Vector3(0.0f, mFixParam.mCrouchOffset, 0.0f);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(mFixParam.mAngleOfView);
    if (mCameraBox && mCameraBox->mViewDistance > 0) {
        float distance = (mCamera.GetPosition() - mCamera.GetTarget()).GetLength();
        float size = mCameraBox->mViewDistance * tanf(mFixParam.mAngleOfView / 2.0f);
        float angle = 2.0f * (float)atan(size / distance);
        mCamera.SetAngleOfView(MIN(angle, mFixParam.mAngleOfView));
    }
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
}

// 0x80388C44
void GameCamera::UpdateFixRotY(const CharaTask* player) {
    float rotationY = atn::math::DegreeToRadian(mFixRotYParam.mRollSpeed);
    atn::Vector3 offset(mFixRotYParam.mOffsetX, mFixRotYParam.mOffsetY, mFixRotYParam.mOffsetZ);
    offset.Transform(atn::RotMatrix('y', (float)M_PI + rotationY));
    atn::Vector3 target = player->GetControlPosition() + offset;
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('x', -mFixRotYParam.mPitch));
    direction.Transform(atn::RotMatrix('y', (float)M_PI + rotationY));
    atn::Vector3 position = target + direction * mFixRotYParam.mLength;

    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, target, position,
                                                  atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        position = entry.mPosition;
        position += -direction * 0.1f;
        if (mInterpCount < 10) {
            mInterpCount++;
        }
        position = atn::Lerp(mCamera.GetPosition(), position, mInterpCount / 10.0f);
    } else {
        if (mInterpCount > 0) {
            mInterpCount--;
        }
        position = atn::Lerp(mCamera.GetPosition(), position, 1.0f - mInterpCount / 10.0f);
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(mFixRotYParam.mAngleOfView);
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 1, 1);
}

// 0x80389060
void GameCamera::UpdateMode12(const CharaTask* player) {
    atn::Vector3 target = player->GetPosition();
    atn::Vector3 front(0.0f, 0.0f, 10.0f);
    front.Transform(atn::RotMatrix('y', player->GetRotation().y));
    target += front;

    atn::Vector3 position = player->GetPosition();
    atn::Vector3 offset(0.0f, 35.0f, -20.0f);
    offset.Transform(atn::RotMatrix('y', player->GetRotation().y));
    position += offset;
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 1);
}

// 0x80389210
void GameCamera::UpdateThrown(const CharaTask* player) {
    atn::Vector3 target = player->GetPosition();
    atn::Vector3 direction = target - (player->GetControlPosition() + atn::Vector3(0.0f, -5.0f, 0.0f));
    atn::Vector3 position = target + direction.GetNormalize() * 40.0f;
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 1);
}

// 0x803893A0
void GameCamera::UpdateThrustForCrab(const CharaTask* player) {
    atn::Vector3 target = player->GetPosition();
    target.y += 20.451f;
    atn::Vector3 offset = atn::RotMatrix('y', player->GetRotation().y) * atn::Vector3(0.4f, 0.2f, 1.0f).GetNormalize();
    offset *= 30.0f;
    atn::Vector3 position = target - offset;
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 0);
}

// 0x8038952C
void GameCamera::UpdateThrustForKraken(const CharaTask* player) {
    atn::Vector3 target = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
    atn::Vector3 position = player->GetControlPosition() + atn::Vector3(0.0f, 50.0f, 0.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 0);
}

// 0x80389678
void GameCamera::UpdateFixProgram(const CharaTask* player) {
    atn::Vector3 position = mFixProgramParam.mPosition;
    atn::Vector3 target = mFixProgramParam.mTarget;
    if (mFixProgramParam.mPlayerOffset) {
        atn::Matrix3x4 matrix = atn::RotMatrix('y', player->GetRotation().y);
        position.Transform(matrix);
        target.Transform(matrix);
        position += player->GetPosition();
        target += player->GetPosition();
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(mFixProgramParam.mAngleOfView);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 0);
}

// 0x803897EC
void GameCamera::UpdateThrustForGhoul(const CharaTask* player) {
    mSkipCollision = player->GetModel()->GetMotionFrame(0) < 67.0f;
    UpdateDefault(player);
    mSkipCollision = 0;
}

// 0x80389838
void GameCamera::SetMode(int mode) {
    if (mMode != mode) {
        mPrevMode = mMode;
        mMode = mode;
        mModeFrame = 0;
        mIsTurning = 0;
        mInterpCount = 0;
        mStickPitch = 0.0f;
        mStickPitchSpeed = 0.0f;
        mStickRollSpeed = 0.0f;
        mAimSpeedX = 0.0f;
        mAimSpeedY = 0.0f;
        Config::instance_->GetKeyInput().mKeepDirectionFrame = 3;
    }
}

// 0x80389884
void GameCamera::SetRestoreMode(int mode) {
    if (mCameraBox && (mCameraBox->mFlags & gs::CameraBox::FLAG_DEPTH_OF_FIELD) == gs::CameraBox::FLAG_DEPTH_OF_FIELD) {
        if (!mIsBoxDof) {
            mSavedDof = atn::RenderConfig::instance_->GetDof();
            atn::RenderConfig::instance_->SetDof(mBoxDof);
            mIsBoxDof = 1;
        }
    } else if (mIsBoxDof) {
        atn::RenderConfig::instance_->SetDof(mSavedDof);
        mIsBoxDof = 0;
    }
    mMapMode = mode;
}

// 0x80389A00
void GameCamera::StartDefault(const CharaTask* player) {
    if (mPrevMode == MODE_CROUCH && !player->GetMainArms() && mAttention.mEnable) {
        StartInterpolation(mCamera, 0.1f);
        mPrevMode = mMode;
        StartRollBack(player, 1, 1, -1.0f);
        mTarget = 0;
        mAttention.mTime = mAttention.mDuration;
        ApplyEffects();
    } else if (mPrevMode != MODE_FIX || !mMapParamChange.IsActive()) {
        if (!(mPrevMode >= MODE_THROWN && mPrevMode <= MODE_THRUST_FOR_KRAKEN) &&
            !(mPrevMode >= MODE_FIX && mPrevMode <= MODE_FIX_ROT_Y) && mPrevMode != MODE_HIDE) {
            StartRollBack(player, 1, 1, -1.0f);
            mPrevMode = mMode;
        } else {
            mPrevMode = mMode;
        }
        mTarget = 0;
        UpdateDefault(player);
    } else {
        if (mModeFrame == 0) {
            mBackupParam.mPosition = mCamera.GetPosition();
            mBackupParam.mTarget = mCamera.GetTarget();
            mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
        }
        mTarget = 0;
        UpdateDefault(player);
        mMapParamChange.Update();
        float rate = 1.0f - mMapParamChange.mRate;
        if (mMapParamChange.mRate < mMapParamChange.mStep) {
            mMapParamChange.End();
        }

        // Moves at once if the two directions differ by more than 45 degrees.
        atn::Vector3 direction = mCamera.GetPosition() - mCamera.GetTarget();
        direction.y = 0.0f;
        if (direction.GetSquareLength() > 0.0f) {
            direction.Normalize();
        }
        atn::Vector3 backupDirection = mBackupParam.mPosition - mBackupParam.mTarget;
        backupDirection.y = 0.0f;
        if (backupDirection.GetSquareLength() > 0.0f) {
            backupDirection.Normalize();
        }
        if (direction.Dot(backupDirection) < 0.70710677f) {
            mMapParamChange.End();
            rate = 1.0f;
        }
        mCamera.SetPosition(atn::Lerp(mBackupParam.mPosition, mCamera.GetPosition(), rate));
        mCamera.SetTarget(atn::Lerp(mBackupParam.mTarget, mCamera.GetTarget(), rate));
        mCamera.SetAngleOfView(atn::Lerp(mBackupParam.mAngleOfView, mCamera.GetAngleOfView(), rate));
        mCamera.CalcMatrix();
        ApplyEffects();
    }
    for (int i = 0; i < 8; i++) {
        mPositionHistory[i].x = mPositionHistory[i].y = mPositionHistory[i].z = 0.0f;
    }
}

// 0x8038A1B8
void GameCamera::StartChaseRear(const CharaTask* player) {
    mChaseModeChanged = 1;
    mPrevMode = mMode;
    mTarget = 0;
    mIsRollBack = 0;
    UpdateChaseRear(player);
}

// 0x8038A1D8
void GameCamera::StartChase(const CharaTask* player) {
    if (mPrevMode == MODE_CHASE_REAR) {
        mChaseModeChanged = 1;
    }
    mPrevMode = mMode;
    mTarget = 0;
}

// 0x8038A200
void GameCamera::StartControl(const CharaTask* player) {
    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    float angle = mCamera.GetAngleOfView();
    if (mModeFrame == 0) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mBackupParam.mAngleOfView = angle;
    }

    atn::Vector3 newPosition = player->GetPosition();
    atn::Vector3 offset(0.0f, mControlParam.mOffsetY, 0.0f);
    atn::Matrix3x4 matrix = atn::RotMatrix('y', player->GetRotation().y);
    offset.Transform(matrix);
    newPosition += offset;
    offset.Set(0.0f, mControlParam.mOffsetY, mControlParam.mLength);
    offset.Transform(matrix);
    atn::Vector3 newTarget = offset + newPosition;
    position = atn::Lerp(mBackupParam.mPosition, newPosition, mModeFrame / 5.0f);
    target = atn::Lerp(mBackupParam.mTarget, newTarget, mModeFrame / 5.0f);
    angle = atn::Lerp(mBackupParam.mAngleOfView, mControlParam.mAngleOfView, mModeFrame / 5.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 5) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mPrevMode = mMode;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038A5F0
void GameCamera::StartHide(const CharaTask* player) {
    int frame = 15;
    if (mPrevMode == MODE_SHOOT) {
        frame = 5;
    }
    if (mModeFrame == 0) {
        if (mPrevMode == MODE_SHOOT) {
            mSavedPosition = mCamera.GetPosition();
            mSavedTarget = mCamera.GetTarget();
        }
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
        mRollVelocity = 0.0f;
        mRollAcceleration = 0.0f;
        mIsRollBack = 0;
    }
    if (Config::instance_->GetPlayerConfig().mAlwaysBirdview) {
        mPrevMode = mMode;
        mModeFrame = 0;
        mTarget = 0;
        return;
    }

    atn::Vector3 direction = player->mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    rotation.x += mHideParam.mPitch;

    // The side offset depends on the place between the two ends of the cover.
    float side = 0.0f;
    unsigned int flags = player->mHideFlags;
    float length = (player->mHideStart - player->mHideEnd).GetLength();
    float length0 = (player->GetPosition() - player->mHideStart).GetLength();
    float length1 = (player->GetPosition() - player->mHideEnd).GetLength();
    float sideRate = MIN(1.0f, length0 / length);
    if ((flags & GameScene::HideWall::FLAG_START_EDGE) == GameScene::HideWall::FLAG_START_EDGE) {
        if ((flags & GameScene::HideWall::FLAG_END_EDGE) == GameScene::HideWall::FLAG_END_EDGE) {
            side = atn::Lerp(-mHideParam.mOffsetX, mHideParam.mOffsetX, sideRate);
        } else {
            side = atn::Lerp(-mHideParam.mOffsetX, 0.0f, sideRate);
        }
    } else if ((flags & GameScene::HideWall::FLAG_END_EDGE) == GameScene::HideWall::FLAG_END_EDGE) {
        side = atn::Lerp(0.0f, mHideParam.mOffsetX, sideRate);
    }

    float height = mHideParam.mOffsetY;
    if (player->GetHideLow()) {
        height -= mHideParam.mCrouchOffset;
    }
    atn::Vector3 target = player->GetPosition();
    target.y += height;
    target.x += side * cosf(rotation.y);
    target.z += -side * sinf(rotation.y);
    atn::Vector3 position(0.0f, 0.0f, 1.0f);
    position.Transform(atn::EulerMatrix(rotation));
    position *= -mHideParam.mLength;
    position += target;
    float angle = mHideParam.mAngleOfView;

    float rate = 0.5f * (1.0f + sinf((float)M_PI * ((float)mModeFrame / frame) - (float)M_PI / 2.0f));
    position = atn::Lerp(mBackupParam.mPosition, position, rate);
    target = atn::Lerp(mBackupParam.mTarget, target, rate);
    angle = atn::Lerp(mBackupParam.mAngleOfView, angle, rate);
    CheckCollision(player, mHideParam, position, target);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 1);
    if (++mModeFrame > frame) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mPrevMode = mMode;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038AEF0
void GameCamera::MoveFromBackup(const atn::Vector3& newPosition, const atn::Vector3& newTarget, const CharaTask* player,
                                int checkColli, float newAngle, float rate) {
    atn::Vector3 position = atn::Lerp(mBackupParam.mPosition, newPosition, rate);
    atn::Vector3 target = atn::Lerp(mBackupParam.mTarget, newTarget, rate);
    float angle = atn::Lerp(mBackupParam.mAngleOfView, newAngle, rate);
    if (checkColli) {
        CheckChantCollision(player, mChantParam, position, target, player->GetPosition());
    }

    // Keeps the target away from the vertical line through the position.
    atn::Vector3 offset = target - position;
    if (offset.x * offset.x + offset.z * offset.z < 1.0f) {
        atn::Vector3 direction(offset.x, 0.0f, offset.z);
        if (direction.GetSquareLength() < 0.0001f) {
            direction.Set(0.0f, 0.0f, 1.0f);
        } else {
            direction.Normalize();
        }
        target += direction;
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
}

// 0x8038B148
void GameCamera::StartShoot(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();

        float x = -mShootParam.mOffsetX;
        float y = mShootParam.mOffsetY;
        if (player->GetHideSide() == CharaPointMove::HIDE_SIDE_END ||
            (player->GetHideSide() == CharaPointMove::HIDE_SIDE_OVER && player->mHideForward)) {
            x = -x - 0.5f;
        }
        mAimOffsetX = x;
        mAimOffsetY = y;
        mAimOffsetZ = 0.0f;
        switch (player->GetCharaId()) {
            case db::CHARA_ID_MP_LIZARD_ELITE:
            case db::CHARA_ID_MP_GURG_GUARD:
            case db::CHARA_ID_MP_GURG_MAGE:
            case db::CHARA_ID_MP_GURG_ELITE:
            case db::CHARA_ID_MP_ZESHA:
            case db::CHARA_ID_MP_ZEFA:
            case db::CHARA_ID_MP_UNDEAD_W_SWORD:
            case db::CHARA_ID_MP_UNDEAD_MAGE:
            case db::CHARA_ID_MP_ZANGURG:
            case db::CHARA_ID_MP_BERITH:
                mAimOffsetX = mAimOffsetX > 0.0f ? 6.5f : -6.5f;
                break;
            default:
                if (player->mProtectorParts[EquipParam::CATEGORY_UPPER] &&
                    player->mProtectorParts[EquipParam::CATEGORY_UPPER]->GetKind() == Protector::KIND_DRAGON) {
                    mAimOffsetX = mAimOffsetX > 0.0f ? 6.5f : -6.5f;
                }
                break;
        }
    }

    float angle = mShootParam.mAngleOfView;
    atn::Vector3 position;
    atn::Vector3 target;
    if (!player->mMovedAfterHideSide) {
        position = mSavedPosition;
        target = mSavedTarget;
    } else {
        float x = mAimOffsetX;
        float y = mAimOffsetY;
        atn::Vector3 center = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
        atn::Vector3 offset(x, y, mShootParam.mOffsetZ);
        float step = -2.0f;
        if (GameTask::instance_ && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN)) {
            step = 2.0f;
        }
        mAimOffsetZAdd += step;
        mAimOffsetZAdd = MIN(MAX(0.0f, mAimOffsetZAdd), 10.0f);
        offset.z += mAimOffsetZAdd;

        atn::Matrix3x4 matrix = atn::RotMatrix('y', player->GetRotation().y);
        offset.Transform(matrix);
        position = offset + center;
        offset.Set(x, y, mShootParam.mLength);
        offset.Transform(matrix);
        target = offset + center;
        target.y += mShootParam.mCrouchOffset;
    }
    MoveFromBackup(position, target, player, 0, angle, mModeFrame / 5.0f);
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 5) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
        mHipsPosition = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
    }
    mTarget = 0;
    mTurnChara = 0;
}

// 0x8038B650
void GameCamera::StartCrouch(const CharaTask* player) {
    if (mModeFrame == 0) {
        if (mPrevMode == MODE_SHOOT) {
            atn::Vector3 direction = mDrawCamera.GetDirection();
            atn::Vector3 start = mDrawCamera.GetPosition();
            atn::Vector3 end = mDrawCamera.GetTarget();
            atn::ColliResult entry;
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, start + direction * 800.0f,
                                                          atn::ColliAttribute::FLAG_PASS_SHOT, &player->mColliCapsule,
                                                          0)) {
                end = entry.mContact;
            } else {
                end = start + direction * 800.0f;
            }
            mSavedTarget = end;
            if (mAimOffsetX < 0.0f) {
                mAimOffsetX = -mCrouchParam.mOffsetX;
            } else {
                mAimOffsetX = mCrouchParam.mOffsetX;
            }
            mAimOffsetY = mCrouchParam.mOffsetY;
        } else {
            mAimOffsetX = -mCrouchParam.mOffsetX;
            mAimOffsetY = mCrouchParam.mOffsetY;
        }
        mAimOffsetZ = mCrouchParam.mOffsetZ;
        if (!player->GetCrouch()) {
            mAimOffsetX = mAimOffsetX > 0.0f ? 10.0f : -10.0f;
            mAimOffsetY = 18.0f;
            mAimOffsetZ -= 20.0f;
        } else {
            switch (player->GetCharaId()) {
                case db::CHARA_ID_MP_LIZARD_ELITE:
                case db::CHARA_ID_MP_GURG_GUARD:
                case db::CHARA_ID_MP_GURG_MAGE:
                case db::CHARA_ID_MP_GURG_ELITE:
                case db::CHARA_ID_MP_ZESHA:
                case db::CHARA_ID_MP_ZEFA:
                case db::CHARA_ID_MP_UNDEAD_W_SWORD:
                case db::CHARA_ID_MP_UNDEAD_MAGE:
                    mAimOffsetX = mAimOffsetX > 0.0f ? 7.0f : -7.0f;
                    break;
                case db::CHARA_ID_MP_ZANGURG:
                    mAimOffsetX = mAimOffsetX > 0.0f ? 6.0f : -6.0f;
                    mAimOffsetY += 10.0f;
                    break;
                case db::CHARA_ID_MP_BERITH:
                    mAimOffsetX = 3.0f;
                    mAimOffsetY += 12.0f;
                    break;
                default:
                    if (player->mProtectorParts[EquipParam::CATEGORY_UPPER] &&
                        player->mProtectorParts[EquipParam::CATEGORY_UPPER]->GetKind() == Protector::KIND_DRAGON) {
                        mAimOffsetX = mAimOffsetX > 0.0f ? 6.5f : -6.5f;
                    }
                    break;
            }
        }
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }

    float x = mAimOffsetX;
    float y = mAimOffsetY;
    if (player->GetCrouch() && player->mArmsNo >= 0) {
        y -= mCrouchParam.mCrouchOffset;
    }
    atn::Vector3 offset(x, y, mAimOffsetZ);
    float step = -2.0f;
    if (GameTask::instance_ && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN)) {
        step = 2.0f;
    }
    mAimOffsetZAdd += step;
    mAimOffsetZAdd = MIN(MAX(0.0f, mAimOffsetZAdd), 10.0f);
    offset.z += mAimOffsetZAdd;

    atn::Matrix3x4 matrix = atn::RotMatrix('y', player->GetRotation().y);
    offset.Transform(matrix);
    atn::Vector3 position = offset + player->GetPosition();
    offset.Set(x, y, mCrouchParam.mLength);
    offset.Transform(matrix);
    atn::Vector3 target = offset + player->GetPosition();
    float angle = !player->GetCrouch() ? atn::math::DegreeToRadian(60.0f) : mCrouchParam.mAngleOfView;
    if (mPrevMode == MODE_SHOOT) {
        float length = (target - position).GetLength();
        atn::Vector3 direction = (mSavedTarget - position).GetNormalize();
        target = direction * length + position;
    }
    MoveFromBackup(position, target, player, 0, angle, mModeFrame / 5.0f);
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 5) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
    mTurnChara = 0;
}

// 0x8038BD78
void GameCamera::StartChant(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }

    const atn::Vector3& up = mCamera.GetUpVector();
    atn::Vector3 center = player->GetSkillTargetPosition();
    if (!Config::Order()->mFloatInChant) {
        center = (player->GetSkillTargetPosition() + player->GetPosition()) * 0.5f;
    }
    atn::Vector3 target = center;
    atn::Vector3 direction = target - player->GetPosition();
    direction.Normalize();
    atn::Vector3 position = player->GetPosition() + direction * mChantParam.mOffsetZ;
    position.y += mChantParam.mOffsetY;
    position += direction.Cross(up) * mChantParam.mOffsetX;
    float angle = mChantParam.mAngleOfView;
    MoveFromBackup(position, target, player, 1, angle, mModeFrame / 15.0f);
    ApplyEffects(0, 1, 0, 0);
    if (++mModeFrame > 15) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038C070
void GameCamera::StartBirdView(const CharaTask* player) {
    int frame = 45;
    if (!GameTask::instance_ || GameTask::instance_->GetState() == GameTask::STATE_REPLAY ||
        GameTask::instance_->GetState() == GameTask::STATE_BATTLE_VIEW) {
        frame = 10;
    }
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }

    atn::Vector3 offset(0.0f, 0.0f, -mBirdViewParam.mLength);
    offset.Transform(atn::EulerMatrix(mBirdViewParam.mPitch, -mBirdViewRotationY, 0.0f));
    offset += atn::Vector3(mBirdViewParam.mOffsetX, mBirdViewParam.mOffsetY, mBirdViewParam.mOffsetZ);
    offset += mBirdViewTarget;

    float rate = (1.0f - cosf((float)M_PI * mModeFrame / frame)) / 2.0f;
    atn::Vector3 position = atn::Lerp(mBackupParam.mPosition, offset, rate);
    atn::Vector3 target = atn::Lerp(mBackupParam.mTarget, mBirdViewTarget, rate);
    float angle = atn::Lerp(mBackupParam.mAngleOfView, mBirdViewParam.mAngleOfView, rate);
    if (mBirdViewCheckCollision) {
        CheckBirdViewCollision(player, mBirdViewParam, position, target, target);
    }
    if (position.x == target.x && position.z == target.z) {
        position.x += 0.1f;
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(angle);
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
    if (++mModeFrame > frame) {
        mBackupParam.mPosition = position;
        mBackupParam.mTarget = target;
        mBaseTarget = target;
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038C5B0
void GameCamera::StartWallUp(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
        mSavedTarget = player->GetProgramAction().mTarget;
    }

    atn::Vector3 position = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    atn::Vector3 up = mCamera.GetUpVector();
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('y', player->GetRotation().y));
    direction = -direction;
    position = player->GetPosition();
    float height = 50.0f;
    position.y += height;
    position += direction.Cross(up) * mChantParam.mOffsetX;
    target = player->GetPosition();
    target.y += 12.0f;
    target = atn::Lerp(mBackupParam.mTarget, target, MIN(1.0f, mModeFrame / 10.0f));
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(
        atn::Lerp(mBackupParam.mAngleOfView, mWallUpParam.mAngleOfView, MIN(1.0f, mModeFrame / 10.0f)));
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
    if (++mModeFrame > 10) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038C928
void GameCamera::StartFix(const CharaTask* player) {
    mBackupParam.mPosition = mCamera.GetPosition();
    mBackupParam.mTarget = mCamera.GetTarget();
    mBackupParam.mAngleOfView = mCamera.GetAngleOfView();

    float rate = 1.0f;
    if (mMapParamChange.IsActive()) {
        mMapParamChange.Update();
        rate = 1.0f - mMapParamChange.mRate;
        if (mMapParamChange.mRate < mMapParamChange.mStep) {
            mMapParamChange.End();
        }
    }

    atn::Vector3 position(mFixParam.mOffsetX, mFixParam.mOffsetY, mFixParam.mOffsetZ);
    atn::Vector3 target = player->GetControlPosition() + atn::Vector3(0.0f, mFixParam.mCrouchOffset, 0.0f);
    float angle = mFixParam.mAngleOfView;
    if (mCameraBox && mCameraBox->mViewDistance > 0) {
        float distance = (position - target).GetLength();
        float size = mCameraBox->mViewDistance * tanf(mFixParam.mAngleOfView / 2.0f);
        angle = 2.0f * (float)atan(size / distance);
        angle = MIN(angle, mFixParam.mAngleOfView);
    }

    // No movement if the new direction is too far from the old one.
    atn::Vector3 direction = position - target;
    direction.y = 0.0f;
    if (direction.GetSquareLength() > 0.0f) {
        direction.Normalize();
    }
    atn::Vector3 prevDirection = mBackupParam.mPosition - mBackupParam.mTarget;
    prevDirection.y = 0.0f;
    if (prevDirection.GetSquareLength() > 0.0f) {
        prevDirection.Normalize();
    }
    if (direction.Dot(prevDirection) < 0.70710677f) {
        rate = 1.0f;
    }

    mModeFrame++;
    if (rate >= 1.0f) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mCamera.SetPosition(atn::Lerp(mBackupParam.mPosition, position, rate));
    mCamera.SetTarget(atn::Lerp(mBackupParam.mTarget, target, rate));
    mCamera.SetAngleOfView(atn::Lerp(mBackupParam.mAngleOfView, angle, rate));
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 0, 0);
}

// 0x8038CD94
void GameCamera::StartFixRotY(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    float rotationY = atn::math::DegreeToRadian(mFixRotYParam.mRollSpeed);
    atn::Vector3 offset(mFixRotYParam.mOffsetX, mFixRotYParam.mOffsetY, mFixRotYParam.mOffsetZ);
    offset.Transform(atn::RotMatrix('y', (float)M_PI + rotationY));
    atn::Vector3 target = player->GetControlPosition() + offset;
    atn::Vector3 direction(0.0f, 0.0f, 1.0f);
    direction.Transform(atn::RotMatrix('x', -mFixRotYParam.mPitch));
    direction.Transform(atn::RotMatrix('y', (float)M_PI + rotationY));
    atn::Vector3 position = target + direction * mFixRotYParam.mLength;

    float rate = 1.0f;
    if (mMapParamChange.IsActive()) {
        mMapParamChange.Update();
        rate = (1.0f - cosf((float)M_PI * (1.0f - mMapParamChange.mRate))) / 2.0f;
        if (mMapParamChange.mRate < mMapParamChange.mStep) {
            mMapParamChange.End();
        }
    }
    mCamera.SetPosition(atn::Lerp(mBackupParam.mPosition, position, rate));
    mCamera.SetTarget(atn::Lerp(mBackupParam.mTarget, target, rate));
    mCamera.SetAngleOfView(atn::Lerp(mBackupParam.mAngleOfView, mFixRotYParam.mAngleOfView, rate));
    mCamera.CalcMatrix();
    ApplyEffects(0, 1, 1, 1);
    mModeFrame++;
    if (rate >= 1.0f) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038D1C0
void GameCamera::StartMode12(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    atn::Vector3 target = player->GetPosition();
    atn::Vector3 front(0.0f, 0.0f, 10.0f);
    front.Transform(atn::RotMatrix('y', player->GetRotation().y));
    target += front;
    target = atn::Lerp(mBackupParam.mTarget, target, mModeFrame / 30.0f);

    atn::Vector3 position = player->GetPosition();
    atn::Vector3 offset(0.0f, 35.0f, -20.0f);
    offset.Transform(atn::RotMatrix('y', player->GetRotation().y));
    position += offset;
    position = atn::Lerp(mBackupParam.mPosition, position, mModeFrame / 30.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 30) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038D4D4
void GameCamera::StartThrown(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    atn::Vector3 target = player->GetPosition();
    atn::Vector3 direction = target - (player->GetControlPosition() + atn::Vector3(0.0f, -5.0f, 0.0f));
    target = atn::Lerp(mBackupParam.mTarget, target, mModeFrame / 10.0f);
    atn::Vector3 position = target + direction.GetNormalize() * 40.0f;
    position = atn::Lerp(mBackupParam.mPosition, position, mModeFrame / 10.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 10) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038D854
void GameCamera::StartThrustForCrab(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mDirection = mBackupParam.mTarget - mBackupParam.mPosition;
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    atn::Vector3 target = player->GetPosition();
    target.y += 20.451f;
    atn::Vector3 offset = atn::RotMatrix('y', player->GetRotation().y) * atn::Vector3(0.4f, 0.2f, 1.0f).GetNormalize();
    offset *= 30.0f;
    atn::Vector3 position = target - offset;
    target = atn::Lerp(mBackupParam.mTarget, target, mModeFrame / 23.0f);
    position = atn::Lerp(mBackupParam.mPosition, position, mModeFrame / 23.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 23) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038DBE4
void GameCamera::StartThrustForKraken(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mDirection = mBackupParam.mTarget - mBackupParam.mPosition;
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    atn::Vector3 target = player->GetModel()->GetNodeMatrix("hips")->GetTranslation();
    atn::Vector3 position = player->GetControlPosition() + atn::Vector3(0.0f, 50.0f, 0.0f);
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 0, 0);
    if (++mModeFrame > 1) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
    mTarget = 0;
}

// 0x8038DDE0
void GameCamera::StartFixProgram(const CharaTask* player) {
    mPrevMode = mMode;
    atn::Vector3 target;
    atn::Vector3 position;
    mFixProgramParam.GetPoints(position, target);
    if (mFixProgramParam.mPlayerOffset) {
        atn::Matrix3x4 matrix = atn::RotMatrix('y', player->GetRotation().y);
        position.Transform(matrix);
        target.Transform(matrix);
        position += player->GetPosition();
        target += player->GetPosition();
    }
    mCamera.SetPosition(position);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView(mFixProgramParam.mAngleOfView);
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 0);
}

// 0x8038DF5C
void GameCamera::StartThrustForGhoul(const CharaTask* player) {
    if (mModeFrame == 0) {
        mBackupParam.mPosition = mCamera.GetPosition();
        mBackupParam.mTarget = mCamera.GetTarget();
        mBackupParam.mAngleOfView = mCamera.GetAngleOfView();
    }
    mTarget = 0;
    mSkipCollision = 1;
    UpdateDefault(player);
    mSkipCollision = 0;

    float rate = 0.5f * (1.0f + sinf((float)M_PI * (mModeFrame / 30.0f) - (float)M_PI / 2.0f));
    mCamera.SetPosition(atn::Lerp(mBackupParam.mPosition, mCamera.GetPosition(), rate));
    mCamera.SetTarget(atn::Lerp(mBackupParam.mTarget, mCamera.GetTarget(), rate));
    mCamera.SetAngleOfView(atn::Lerp(mBackupParam.mAngleOfView, mCamera.GetAngleOfView(), rate));
    mCamera.CalcMatrix();
    ApplyEffects(1, 1, 1, 1);
    if (++mModeFrame >= 30) {
        mPrevMode = mMode;
        mIsTurning = 0;
        mTurnFrame = 6;
        mModeFrame = 0;
    }
}

// 0x8038E23C
void GameCamera::CheckCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                              const atn::Vector3& target) {
    if (param.mCheckCollision) {
        atn::Vector3 end = position;
        atn::Vector3 start = player->GetPosition();
        start.y += param.mOffsetY;
        if (mMode == MODE_HIDE && player->GetHideLow()) {
            start.y -= param.mCrouchOffset;
        }

        atn::ColliResult entry;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            mCollisionFrame++;
            atn::Vector3 hit;
            hit = entry.mPosition;
            hit += entry.mNormal;
            atn::ColliList::instance_->FindSphereHit(&entry, hit, atn::Vector3(0.0f, 0.0f, 0.0f), 1.0f,
                                                     atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0);
            hit = entry.mPosition;
            if (mCollisionFrame >= 8) {
                position = hit;
            } else {
                position = atn::Lerp(position, hit, mCollisionFrame / 8.0f);
            }
        } else if (mMode == MODE_HIDE) {
            if (mCollisionFrame > 8) {
                mCollisionFrame = 8;
            }
            if (mCollisionFrame > 0) {
                mCollisionFrame--;
            }
            if (mCollisionFrame > 0) {
                position = atn::Lerp(position, mCamera.GetPosition(), mCollisionFrame / 8.0f);
            }
        } else {
            mCollisionFrame = 0;
        }
    }
}

// 0x8038E540
void GameCamera::CheckChantCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                              const atn::Vector3& target, const atn::Vector3& base) {
    float radius = Config::instance_->GetCameraRadius();
    atn::ColliResult entry;
    float top = position.y + 50.0f;
    float height = 30.0f;
    atn::Vector3 start;
    atn::Vector3 end;
    if (HasCeiling()) {
        start = base;
        end = base;
        end.y = position.y + 2.0f;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0, 0)) {
            atn::Vector3 hit = position;
            hit.y = entry.mPosition.y - 2.0f;
            position = hit;
            height = MIN(height, position.y - base.y);
            top = MIN(top, position.y);
        }
    }

    start = base;
    end = position;
    start.y += height;
    end.y = start.y;
    atn::Vector3 direction = end - start;
    direction.Normalize();
    end += direction * radius;
    unsigned int mask = atn::ColliList::QUERY_ONLY_BIRD_VIEW;
    if (!HasCeiling()) {
        mask = atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliList::QUERY_NO_CHARA;
    }
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, 0)) {
        atn::Vector3 hit = entry.mPosition - direction * radius;
        hit.y = position.y;
        atn::Vector3 move = hit - position;
        hit.y += MIN(20.0f, move.GetLength());
        hit.y = MIN(top, hit.y);
        position = hit;
        mCollisionFrame++;
    } else {
        mCollisionFrame--;
    }
    mCollisionFrame = MIN(8, MAX(0, mCollisionFrame));
    if (mCollisionFrame > 0) {
        position = atn::Lerp(position, mCamera.GetPosition(), 0.5f * (mCollisionFrame / 8.0f));
    }
}

// 0x8038E9B0
void GameCamera::CheckBirdViewCollision(const CharaTask* player, const Param& param, atn::Vector3& position,
                              atn::Vector3& target, const atn::Vector3& base) {
    if (!HasCeiling()) {
        float radius = Config::instance_->GetCameraRadius();
        atn::ColliResult entry;
        float top = position.y + 50.0f;
        float height = 30.0f;
        atn::Vector3 start = base;
        atn::Vector3 end = position;
        start.y += height;
        end.y = start.y;
        atn::Vector3 direction = end - start;
        direction.Normalize();
        end += direction * radius;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            atn::Vector3 hit = entry.mPosition - direction * radius;
            hit.y = position.y;
            atn::Vector3 move = hit - position;
            hit.y += MIN(20.0f, move.GetLength());
            hit.y = MIN(top, hit.y);
            position = hit;
        }
    } else {
        float radius = Config::instance_->GetCameraRadius();
        atn::ColliResult entry;
        atn::Vector3 start;
        atn::Vector3 end;
        atn::Vector3 eye = target;
        start = base;
        end = position;
        start.y += radius;
        end.y = start.y;
        atn::Vector3 direction = end - start;
        direction.Normalize();
        end += direction * radius;
        for (int i = 0; i < 2; i++) {
            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0,
                                                          0)) {
                atn::Vector3 hit = entry.mPosition - direction * radius;
                hit.y = position.y;
                atn::Vector3 move = hit - position;
                hit.y += MIN(20.0f, move.GetLength());
                position = hit;
                break;
            }
            start.y += 10.0f;
            end.y = start.y;
        }

        start = position;
        end = target;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0, 0)) {
            eye = entry.mPosition;
        }
        start = eye;
        end = position;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_ONLY_BIRD_VIEW, 0, 0)) {
            mCollisionFrame++;
            atn::Vector3 hit = entry.mPosition;
            if (mCollisionFrame < 8) {
                hit = atn::Lerp(position, hit, mCollisionFrame / 8.0f);
            }
            position = hit;
        } else {
            mCollisionFrame = 0;
        }
    }
}

// 0x8038EF94
void GameCamera::SetModeParam(const Param& param, int mode) {
    switch (mode) {
    case MODE_DEFAULT:
        mDefaultParam = param;
        break;
    case MODE_HIDE:
        mHideParam = param;
        break;
    case MODE_SHOOT:
        mShootParam = param;
        break;
    case MODE_CROUCH:
        mCrouchParam = param;
        break;
    case MODE_CONTROL:
        mControlParam = param;
        break;
    case MODE_CHANT:
        mChantParam = param;
        break;
    case MODE_CHASE:
        mChaseParam = param;
        break;
    case MODE_CHASE_REAR:
        mChaseRearParam = param;
        break;
    case MODE_BIRD_VIEW:
        mBirdViewParam = param;
        break;
    case MODE_FIX:
        mFixParam = param;
        Config::instance_->GetKeyInput().mKeepDirectionFrame = 3;
        break;
    case MODE_FIX_ROT_Y:
        if (mMode == mode) {
            mPrevMode = MODE_DEFAULT;
            mModeFrame = 0;
        }
        mFixRotYParam = param;
        break;
    }
}

// 0x8038F52C
void GameCamera::CheckModeChange(const CharaTask* player) {
    int changed = 0;
    if (mMode != MODE_BIRD_VIEW && mMode != MODE_19) {
        if (player->GetHide()) {
            if (player->GetHideSide()) {
                SetMode(MODE_SHOOT);
            } else {
                SetMode(MODE_HIDE);
            }
        } else if (player->GetCrouch()) {
            SetMode(MODE_CROUCH);
        } else if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
            switch (player->GetCtrlModeSub()) {
                case CharaTask::CTRL_SUB_CHARGE:
            case CharaTask::CTRL_SUB_CANNON_TARGET:
            case CharaTask::CTRL_SUB_CANNON_THROW:
                    SetMode(MODE_CHANT);
                    break;
            case CharaTask::CTRL_SUB_CHARGE_ATTACK: {
                    float frame = player->GetModel()->GetMotionFrame(0);
                    float endFrame = player->GetModel()->GetMotionEndFrame(0);
                    Param param = mDefaultParam;
                    param.mLength *= 1.6f;
                    param.mAngleOfView *= 1.1f;
                    param.mPitch = atn::math::DegreeToRadian(25.0f);
                    mActionParamChange.Start(3, param, 1.0f);
                    mActionParamChange.mParam.mLength = param.mLength;
                    mActionParamChange.mParam.mAngleOfView = param.mAngleOfView;
                    mActionParamChange.mParam.mPitch = param.mPitch;
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 0, -1.0f);
                    break;
                }
            case CharaTask::CTRL_SUB_CHANT:
                    if (player->GetControl() && player->GetControl()->IsCameraCursor()) {
                        SetMode(MODE_CROUCH);
                    } else {
                        SetMode(MODE_CHANT);
                    }
                    break;
            case CharaTask::CTRL_SUB_MAGIC:
            case CharaTask::CTRL_SUB_MAGIC_END:
                    if (player->GetSkill() && player->GetSkill()->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
                        RestoreMode();
                    }
                    break;
            case CharaTask::CTRL_SUB_WALL_SLASH:
            case CharaTask::CTRL_SUB_WALL_UP:
            case CharaTask::CTRL_SUB_WALL_DOWN:
                    SetMode(MODE_WALL);
                    break;
            case CharaTask::CTRL_SUB_SWAP_ATTACK:
            case CharaTask::CTRL_SUB_DUCK_UNDER_A:
            case CharaTask::CTRL_SUB_DUCK_UNDER_B:
            case CharaTask::CTRL_SUB_DUCK_JOIST:
            case CharaTask::CTRL_SUB_GET_UP:
            case CharaTask::CTRL_SUB_CONSTRICT:
            case CharaTask::CTRL_SUB_CLIFFHANG:
            case CharaTask::CTRL_SUB_LADDER:
                    RestoreMode();
                    StartRollBack(0, 1, -1.0f);
                    break;
            case CharaTask::CTRL_SUB_KNOCKDOWN:
                    RestoreMode();
                    if (player->GetActionMode() != CharaTask::ACTION_MODE_DEAD || !player->IsControlEnd()) {
                        StartRollBack(0, 0, -1.0f);
                    }
                    break;
            case CharaTask::CTRL_SUB_ALLEY_WAY: {
                    Param param = mDefaultParam;
                    param.mOffsetX = 0.0f;
                    mActionParamChange.Start(2, param, 0.1f);
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 0, -1.0f);
                    break;
                }
            case CharaTask::CTRL_SUB_ATTACK:
            case CharaTask::CTRL_SUB_STONE:
            case CharaTask::CTRL_SUB_PARALYZED: {
                    RestoreMode();
                    const SetConfig::CameraConfig& config = SetConfig::GetInstance()->GetCamera();
                    StartRollBack(0, 0, config.mAttackTurnSpeed);
                    break;
                }
            case CharaTask::CTRL_SUB_THROWN:
            case CharaTask::CTRL_SUB_THROWN_AVOID:
                    SetMode(MODE_THROWN);
                    break;
            case CharaTask::CTRL_SUB_THRUST_FOR_CRAB:
                    SetMode(MODE_THRUST_FOR_CRAB);
                    break;
            case CharaTask::CTRL_SUB_THRUST_FOR_KRAKEN:
                    SetMode(MODE_THRUST_FOR_KRAKEN);
                    break;
            case CharaTask::CTRL_SUB_THRUST_FOR_GHOUL:
                    SetMode(MODE_THRUST_FOR_GHOUL);
                    StartRollBack(1, 1, -1.0f);
                    break;
            case CharaTask::CTRL_SUB_MAT_HOLD:
            case CharaTask::CTRL_SUB_MAT_HOLD_DAMAGE:
            case CharaTask::CTRL_SUB_MAT_HOLD_RELEASE:
                    RestoreMode();
                    StartRollBack(1, 1, -1.0f);
                    break;
            case CharaTask::CTRL_SUB_MULTI_ATTACK:
            case CharaTask::CTRL_SUB_GUARD_COUNTER:
            case CharaTask::CTRL_SUB_BREAK_ARMOR: {
                    Param param = mDefaultParam;
                    param.mAngleOfView *= 0.7f;
                    mActionParamChange.Start(3, param, 0.1f);
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 0, -1.0f);
                    break;
                }
            case CharaTask::CTRL_SUB_ATTACK_LAST_ONE: {
                    float frame = player->GetModel()->GetMotionFrame(0);
                    float endFrame = player->GetModel()->GetMotionEndFrame(0);
                    Param param = mDefaultParam;
                    if (player->GetModel()->GetMotionNo(0) == MOTION_ID::CH_ATS09_00) {
                        float down = -atn::math::DegreeToRadian(20.0f);
                        float up = atn::math::DegreeToRadian(10.0f);
                        if (frame > 33.0f) {
                            // BUG: frame is above 33 here, so this is always 1.
                            param.mPitch += atn::Lerp(down, up, MIN(1.0f, (frame - 23.0f) / 4.0f));
                        } else if (frame > 14.0f) {
                            param.mPitch += atn::Lerp(0.0f, down, MIN(1.0f, (frame - 14.0f) / 3.0f));
                        }
                        param.mAngleOfView *= 0.7f;
                    } else if (player->GetModel()->GetMotionNo(0) == MOTION_ID::CH_ATS09_02) {
                        float down = -atn::math::DegreeToRadian(10.0f);
                        float up = atn::math::DegreeToRadian(5.0f);
                        if (frame > 33.0f) {
                            // BUG: frame is above 33 here, so this is always 1.
                            param.mPitch += atn::Lerp(down, up, MIN(1.0f, (frame - 23.0f) / 4.0f));
                        } else if (frame > 14.0f) {
                            param.mPitch += atn::Lerp(0.0f, down, MIN(1.0f, (frame - 14.0f) / 3.0f));
                        }
                        if (frame > endFrame - 13.0f) {
                            float rate = MIN(1.0f, MAX(0.0f, (frame - (endFrame - 13.0f)) / 12.0f));
                            param.mOffsetX = atn::Lerp(-6.0f, param.mOffsetX, rate);
                            param.mOffsetRotY = atn::Lerp(-atn::math::DegreeToRadian(7.0f), param.mOffsetRotY, rate);
                        } else {
                            float rate = MAX(0.0f, MIN(1.0f, (frame - 16.0f) / 10.0f));
                            param.mOffsetX = atn::Lerp(param.mOffsetX, -6.0f, rate);
                            param.mOffsetRotY = atn::Lerp(param.mOffsetRotY, -atn::math::DegreeToRadian(7.0f), rate);
                        }
                        param.mAngleOfView *= 0.6f;
                    } else {
                        float down = -atn::math::DegreeToRadian(15.0f);
                        float up = atn::math::DegreeToRadian(0.0f);
                        if (frame > endFrame - 10.0f) {
                            param.mLength *=
                                atn::Lerp(0.4f, 1.0f, MIN(1.0f, MAX(0.0f, (frame - (endFrame - 10.0f)) / 9.0f)));
                            param.mPitch = atn::Lerp(mActionParamChange.mParam.mPitch, param.mPitch,
                                                     MIN(1.0f, (frame - (endFrame - 10.0f)) / 6.0f));
                        } else if (frame > 33.0f) {
                            param.mPitch += atn::Lerp(down, up, MIN(1.0f, (frame - 23.0f) / 4.0f));
                            param.mLength *= atn::Lerp(0.8f, 0.4f, MIN(1.0f, MAX(0.0f, (frame - 33.0f) / 5.0f)));
                        } else {
                            param.mPitch += atn::Lerp(0.0f, down, MIN(1.0f, MAX(0.0f, (frame - 14.0f) / 3.0f)));
                            param.mLength *= atn::Lerp(1.0f, 0.8f, MIN(1.0f, MAX(0.0f, frame / 5.0f)));
                        }
                    }
                    mActionParamChange.Start(3, param, 0.1f);
                    mActionParamChange.mParam.mPitch = MAX(-atn::math::DegreeToRadian(25.0f), param.mPitch);
                    mActionParamChange.mParam.mAngleOfView = param.mAngleOfView;
                    mActionParamChange.mParam.mLength = param.mLength;
                    mActionParamChange.mParam.mOffsetX = param.mOffsetX;
                    mActionParamChange.mParam.mOffsetRotY = param.mOffsetRotY;
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 1, -1.0f);
                    break;
                }
            case CharaTask::CTRL_SUB_RIDE: {
                    Param param = mDefaultParam;
                    param.mLength = 45.0f;
                    param.mRollSpeed = 0.3f;
                    param.mOffsetX = 25.0f;
                    param.mOffsetY = 10.0f;
                    mActionParamChange.Start(3, param, 0.1f);
                    changed = 1;
                    RestoreMode();
                    break;
                }
            case CharaTask::CTRL_SUB_RIDE_BEAST: {
                    Param param = mDefaultParam;
                    param.mLength = 45.0f;
                    param.mRollSpeed = 0.3f;
                    param.mOffsetX = 25.0f;
                    param.mOffsetY = 10.0f;
                    mActionParamChange.Start(3, param, 0.1f);
                    changed = 1;
                    RestoreMode();
                    break;
                }
            case CharaTask::CTRL_SUB_OVERDRIVE: {
                    Param param = mDefaultParam;
                    if (player->GetModel()->GetMotionFrame(0) < 22.0f) {
                        param.mLength *= 0.6f;
                    } else if (player->GetModel()->GetMotionFrame(0) > 41.0f) {
                        param.mLength *= MAX(1.0f, 1.2f - 0.03f * (player->GetModel()->GetMotionFrame(0) - 41.0f));
                    } else {
                        param.mLength *= MIN(1.2f, 0.6f + 0.15f * (player->GetModel()->GetMotionFrame(0) - 22.0f));
                    }
                    mActionParamChange.Start(3, param, 0.1f);
                    mActionParamChange.mParam.mLength = param.mLength;
                    mActionParamChange.mParam.mOffsetX = param.mOffsetX;
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 0, -1.0f);
                    break;
                }
            case 139: {
                    Param param = mDefaultParam;
                    if (player->GetModel()->GetMotionFrame(0) > player->GetModel()->GetMotionEndFrame(0) - 8.0f) {
                        param.mLength *= atn::Lerp(0.6f, 1.0f,
                                                   MIN(1.0f, (player->GetModel()->GetMotionFrame(0) -
                                                              (player->GetModel()->GetMotionEndFrame(0) - 8.0f)) /
                                                                 8.0f));
                    } else {
                        param.mLength *= 0.6f;
                    }
                    mActionParamChange.Start(3, param, 0.1f);
                    mActionParamChange.mParam.mLength = param.mLength;
                    mActionParamChange.mParam.mOffsetX = param.mOffsetX;
                    changed = 1;
                    RestoreMode();
                    StartRollBack(0, 0, -1.0f);
                    break;
                }
            case CharaTask::CTRL_SUB_BREAK_OPEN:
                    break;
                default:
                    RestoreMode();
                    break;
            }
        } else if (TownTask::GetInstance() && Config::Order()->GetKeyInput().On(CharaPadData::ACTION_LOOK)) {
            SetMode(MODE_CHASE_REAR);
        } else if (ChaseManager::GetInstance() && ChaseManager::GetInstance()->IsChasing()) {
            SetMode(MODE_CHASE);
        } else if (GameTask::Order() && GameTask::Order()->GetCurrentScene()) {
            const gs::CameraBox* box = GameTask::Order()->GetCurrentScene()->FindCameraBox(player);
            if (box) {
                if (box->mCameraKind == gs::CameraBox::CAMERA_KIND_FIX) {
                    SetMode(MODE_FIX);
                } else if (box->mCameraKind == gs::CameraBox::CAMERA_KIND_FIX_ROT_Y) {
                    SetMode(MODE_FIX_ROT_Y);
                } else {
                    RestoreMode();
                }
            } else {
                RestoreMode();
            }
        } else {
            RestoreMode();
        }
    }
    if (!changed && mActionParamChange.mState != ParamChangeSet::STATE_SPECIAL) {
        mActionParamChange.End();
    }
}

// 0x803903E0
void GameCamera::SetBirdViewTarget(const atn::Vector3& target, float rotationY, int leaveWall) {
    mBirdViewTarget = target;
    mBirdViewRotationY = rotationY;
    mBirdViewLeaveWall = leaveWall;
    mBirdViewStart = target;
    mBirdViewHeight = target.y;

    atn::Vector3 center = GetBirdViewCenter(target);
    atn::Vector3 offset = mBirdViewTarget - center;
    offset.y = 0.0f;
    offset.Set(0.0f, 0.0f, offset.GetLength());
    offset.Transform(atn::RotMatrix('y', -mBirdViewRotationY));
    atn::Vector3 newPosition = center + offset;
    newPosition.y = mBirdViewTarget.y;
    mBirdViewTarget = newPosition;

    if (mBirdViewLeaveWall) {
        mBirdViewLeaveWall = 0;
        if (HasCeiling()) {
            float radius = Config::instance_->GetCameraRadius();
            atn::Vector3 from = GetBirdViewCenter(mBirdViewTarget);

            // Leaves a wall: looks for the nearest one in eight directions.
            unsigned int mask = atn::ColliList::QUERY_ONLY_BIRD_VIEW;
            bool found = false;
            float minLength = 1e16f;
            atn::ColliResult nearest;
            for (int i = 0; i < 8; i++) {
                float angle = (float)M_PI / 4.0f * i;
                atn::Vector3 direction(0.0f, 0.0f, 30.0f);
                direction.Transform(atn::RotMatrix('y', angle));
                atn::ColliResult other;
                atn::ColliResult entry;
                atn::Vector3 start;
                start = mBirdViewTarget;
                atn::Vector3 end = GetBirdViewTarget() + direction;
                if (atn::ColliList::instance_->FindSegmentHit(&entry, end, start, mask, 0, 0)) {
                    int hit = atn::ColliList::instance_->FindSegmentHit(&other, start, end, mask, 0, 0);
                    float otherLength = (other.mContact - start).GetLength();
                    float length = (entry.mContact - start).GetLength();
                    if (!hit || length < otherLength - 1.0f) {
                        found = true;
                        if (minLength > length) {
                            minLength = length;
                            nearest = entry;
                        }
                    }
                }
            }
            if (found) {
                atn::Vector3 move = GetBirdViewTarget() - from;
                move.y = 0.0f;
                atn::Vector3 wall = nearest.mContact + nearest.mNormal * radius;
                mBirdViewTarget = wall + move;
            }
        }
    }
}

// 0x80390A88
void GameCamera::ControlBirdView() {
    if (!mBirdViewMovable) {
        return;
    }
    atn::Vector3 move;
    move.x = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    move.y = 0.0f;
    move.z = atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    if (atn::Abs(move.x) < 0.3f) {
        move.x = 0.0f;
    }
    if (atn::Abs(move.z) < 0.3f) {
        move.z = 0.0f;
    }

    int limited = TacView::GetInstance()->IsOpen() == 0;
    float radius = Config::instance_->GetCameraRadius();
    atn::Vector3 position = GetBirdViewCenter(mBirdViewTarget);
    // The test for 0 comes too late, IsOpen has been called above.
    if (TacView::GetInstance() && TacView::GetInstance()->IsOpen()) {
        TacView::Target target = TacView::GetInstance()->GetTarget();
        if (TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_AREA) {
            limited = 1;
        }
        TacView::GetInstance()->SelectTarget(mBirdViewTarget, move, limited, mForceBirdViewTarget);
        if (mForceBirdViewTarget) {
            mForceBirdViewTarget = 0;
        }
    }
    move.Transform(atn::RotMatrix('y', -mBirdViewRotationY));
    move *= Config::instance_->mBirdViewMoveSpeed;

    if (limited) {
        // Stays near the center.
        float minimum = 0.001f;
        float maximum = mBirdViewWideRange ? 800.0f : 400.0f;
        if (mBirdViewWideRange) {
            maximum *= 2.0f;
        }
        int enable = 1;
        atn::Vector3 center = mBirdViewStart;
        const TacView::Area& area = TacView::GetInstance()->GetArea();
        if (area.mKind == TacView::Area::KIND_AREA) {
            if (!TacView::GetInstance()->IsAreaCameraMoving()) {
                minimum = 0.001f;
                maximum = area.mIsWide ? 600.0f : 200.0f;
                center = area.mPosition;
            } else {
                enable = 0;
            }
        }
        if (enable) {
            atn::Vector3 next = mBirdViewTarget;
            atn::Vector3 direction = move;
            atn::Vector3 offset = next + move;
            offset -= center;
            if (offset.GetLength() > 0.0f) {
                next += move;
            } else {
                direction = next + direction - center;
                direction.y = 0.0f;
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                next = direction * (0.00001f + minimum) + center;
            }
            direction = next - center;
            if (maximum < direction.GetLength()) {
                direction.Normalize();
                next = center + direction * maximum;
            }
            next.y = MAX(center.y - 10.0f, MIN(10.0f + center.y, next.y));
            position = GetBirdViewCenter(mBirdViewTarget);
            move = next - position;
            move.y = 0.0f;
        }
    }

    unsigned int mask = atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliList::QUERY_NO_CHARA;
    if (HasCeiling()) {
        mask = atn::ColliList::QUERY_ONLY_BIRD_VIEW;
        position.y += mBirdViewHeight - mBirdViewTarget.y;
        move.y += 0.5f * -radius;
    }
    if (limited) {
        if (TacView::GetInstance() && TacView::GetInstance()->IsAreaCameraMoving()) {
            TacView::GetInstance()->MoveToLastCameraPosition(mBirdViewTarget);
        } else {
            atn::ColliResult entry;
            if (HasCeiling()) {
                int count = 0;
                int baseY = TacView::GetInstance() && TacView::GetInstance()->GetAreaChara() &&
                                    !TacView::GetInstance()->GetAreaChara()->IsPlayer()
                                ? TacView::GetInstance()->GetArea().mPosition.y
                                : mBirdViewStart.y;
                do {
                    if (atn::ColliList::instance_->FindSphereHit(&entry, position, move, radius, mask, 0, -1)) {
                        atn::Vector3 hitMove = entry.mPosition - position;
                        if (entry.mPosition.y - baseY > 20.0f) {
                            // A step that is too high, looks for the wall.
                            atn::Vector3 start;
                            atn::Vector3 end;
                            start = entry.mPosition;
                            end = entry.mPosition;
                            end.y -= 2.0f * radius;
                            count++;
                            if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, -1) &&
                                entry.mNormal.GetSquareLengthXZ() > 0.001f &&
                                move.GetSquareLengthXZ() > 0.001f) {
                                atn::Vector3 side = -entry.mNormal;
                                side.y = 0.0f;
                                side.Normalize();
                                move.y = 0.0f;
                                atn::Vector3 push = side * side.Dot(move);
                                move -= push;
                                move.y = 0.2f * -radius;
                            } else {
                                move *= 0.5f;
                            }
                        } else {
                            mBirdViewHeight += hitMove.y;
                            if (mBirdViewHeight < mBirdViewTarget.y) {
                                mBirdViewHeight = mBirdViewTarget.y;
                            }
                            hitMove.y = 0.0f;
                            mBirdViewTarget += hitMove;
                            break;
                        }
                    } else {
                        move.y = 0.0f;
                        mBirdViewTarget += move;
                        break;
                    }
                    position = mBirdViewTarget;
                    position.y = mBirdViewHeight + radius;
                } while (count < 3);
            } else {
                atn::ColliList::instance_->FindSphereHit(&entry, position, move, radius, mask, 0, 0);
                atn::Vector3 hitMove = entry.mPosition - position;
                hitMove.y = 0.0f;
                mBirdViewTarget += hitMove;
            }
        }
    } else if (TacView::GetInstance()->GetTarget().mType == TacView::Target::TYPE_CHARA) {
        mBirdViewTarget += (TacView::GetInstance()->GetTarget().mChara->GetTacViewPosition() - mBirdViewTarget) * 0.2f;
    } else if (TacView::GetInstance()->GetTarget().mType == TacView::Target::TYPE_SKILL_EFFECT) {
        mBirdViewTarget += (TacView::GetInstance()->GetTarget().mSkillEffect->GetPosition() - mBirdViewTarget) * 0.2f;
    }

    float turn = 0.0f;
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        float stick = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_RIGHT_X, 0);
        if (atn::Abs(stick) < 0.3f) {
            stick = 0.0f;
        }
        turn = stick * -atn::math::DegreeToRadian(5.0f);
    }
    if (!TacView::GetInstance() || !TacView::GetInstance()->IsOpen() || TacView::GetInstance()->mMode) {
        if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            turn -= atn::math::DegreeToRadian(5.0f);
        }
        if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            turn += atn::math::DegreeToRadian(5.0f);
        }
        if (atn::Abs(turn) > 0.001f) {
            mBirdViewRotationY = atn::NormalizeAngle(turn + mBirdViewRotationY);
        }
    }
}

// 0x803918EC
void GameCamera::ApplySwing() {
    if (mAmbientCamera) {
        atn::Vector3 position = mDrawCamera.GetPosition();
        atn::Vector3 direction = mDrawCamera.GetDirection();
        atn::Vector3 up = mDrawCamera.GetUpVector();
        float length = mDrawCamera.GetLength();
        float rate = mAmbientRate;
        if (SetConfig::instance_ && (SetConfig::instance_->GetCamera().mFlags & SetConfig::FLAG_AMBIENT_CAMERA) !=
                                        SetConfig::FLAG_AMBIENT_CAMERA) {
            rate = 0.0f;
        }

        const atn::XSCameraAnimation* anim = mAmbientCamera->GetInstance(0);
        if (mAmbientFrame >= anim->GetEndFrame()) {
            mAmbientFrame = 0.0f;
        }

        atn::Vector3 rotation = anim->GetRotation(mAmbientFrame);
        atn::DegreeToRadian(rotation);
        rotation *= rate;
        up.Transform(atn::EulerMatrix(rotation));

        rotation += atn::GetRotationFromDirection(direction);
        atn::Vector3 front(0.0f, 0.0f, 1.0f);
        front.Transform(atn::EulerMatrix(rotation.x, rotation.y, 0.0f));
        direction = front;
        direction.Normalize();

        atn::Vector3 offset = anim->GetPosition(mAmbientFrame) * rate;
        offset.Transform(atn::RotMatrix('y', rotation.y));
        position += offset;
        atn::Vector3 target = position + direction * length;
        mDrawCamera.SetPosition(position);
        mDrawCamera.SetTarget(target);
        mDrawCamera.SetUpVector(up);
        mAmbientFrame += 1.0f;
    }
}

// 0x803920C8
void GameCamera::ApplyShake() {
    if (mShake.IsActive()) {
        atn::Vector3 target = mDrawCamera.GetTarget();
        atn::Vector3 direction = mDrawCamera.GetDirection();
        atn::Vector3 offset = mShake.CalcOffset();
        offset.Transform(atn::RotMatrix('y', atn::GetRotationFromDirection(direction).y));
        target += offset;
        mDrawCamera.SetTarget(target);
    }
}

// 0x80392510
void GameCamera::ApplyAttention() {
    mDrawCamera.SetTarget(mAttention.UpdateTarget(mDrawCamera.GetTarget()));
    mDrawCamera.SetAngleOfView(mAttention.UpdateAngleOfView(mDrawCamera.GetAngleOfView()));
}

// 0x803928C0
void GameCamera::ApplyProgramOffset() {
    mDrawCamera.SetPosition(mDrawCamera.GetPosition() + mProgramOffset.mPosition);
    mDrawCamera.SetTarget(mDrawCamera.GetTarget() + mProgramOffset.mTarget);
    mDrawCamera.SetAngleOfView(mDrawCamera.GetAngleOfView() + mProgramOffset.mAngleOfView);
}

// 0x80392964
void GameCamera::ApplyEffects(int swing, int shake, int attention, int move) {
    mDrawCamera = mCamera;
    if (attention) {
        ApplyAttention();
    }
    if (move) {
        ApplyInterpolation();
    }
    if (swing) {
        ApplySwing();
    }
    if (shake) {
        ApplyShake();
    }
    ApplyProgramOffset();
    mDrawCamera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(mDrawCamera);
}

// 0x80392C94
void GameCamera::SaveMode(BackupMode& backup) const {
    backup.mMode = mMode;
    backup.mPrevMode = mPrevMode;
    backup.mModeFrame = mModeFrame;
    backup.mPosition = mBackupParam.mPosition;
    backup.mTarget = mBackupParam.mTarget;
    backup.mAngleOfView = mBackupParam.mAngleOfView;
}

// 0x80392CE0
void GameCamera::LoadMode(const BackupMode& backup) {
    mMode = backup.mMode;
    mPrevMode = backup.mPrevMode;
    mModeFrame = backup.mModeFrame;
    mBackupParam.mPosition = backup.mPosition;
    mBackupParam.mTarget = backup.mTarget;
    mBackupParam.mAngleOfView = backup.mAngleOfView;
}

// 0x80392D2C
void GameCamera::StartInterpolation(const atn::Camera& camera, float speed) {
    mMoveCamera = camera;
    mMoveRate = 1.0f;
    mMoveSpeed = speed;
}

// 0x80392FE8
void GameCamera::ApplyInterpolation() {
    if (mMoveRate > 0.0f) {
        atn::Vector3 position = atn::Lerp(mDrawCamera.GetPosition(), mMoveCamera.GetPosition(), mMoveRate);
        atn::Vector3 target = atn::Lerp(mDrawCamera.GetTarget(), mMoveCamera.GetTarget(), mMoveRate);
        atn::Vector3 up = atn::Lerp(mDrawCamera.GetUpVector(), mMoveCamera.GetUpVector(), mMoveRate);
        float angle = atn::Lerp(mDrawCamera.GetAngleOfView(), mMoveCamera.GetAngleOfView(), mMoveRate);
        up.Normalize();
        mDrawCamera.SetPosition(position);
        mDrawCamera.SetTarget(target);
        mDrawCamera.SetUpVector(up);
        mDrawCamera.SetAngleOfView(angle);
        mMoveRate -= mMoveSpeed;
    }
}

// 0x8039328C
void GameCamera::DrawDebugInfo() {
    if (mDrawDebugInfo) {
        atn::DrawHelper* helper = atn::DrawHelper::instance_;
        char text[256];
        sprintf(text, "pos    (%4.2f, %4.2f, %4.2f)", mCamera.GetPosition().x, mCamera.GetPosition().y,
                mCamera.GetPosition().z);
        helper->DrawFont(40.0f, 20.0f, 0.0f, 16.0f, 16.0f, text, 0xFFFFFFFF, false, 0, 0.0f, false);
        sprintf(text, "target (%4.2f, %4.2f, %4.2f)", mCamera.GetTarget().x, mCamera.GetTarget().y,
                mCamera.GetTarget().z);
        helper->DrawFont(40.0f, 36.0f, 0.0f, 16.0f, 16.0f, text, 0xFFFFFFFF, false, 0, 0.0f, false);
        if (mMode == MODE_BIRD_VIEW) {
            helper->DrawLineSphere(mBirdViewTarget, Config::instance_->GetCameraRadius(), 0.0f, 0xFFFFFF00);
        }
    }
}

// 0x803933A4
void GameCamera::StopEffects() {
    mTarget = 0;
    mAttention.mEnable = false;
    mAttention.mTime = 0;
    mTurnOnly = 0;
    mIsTurning = 0;
    mActionParamChange.End();
    SetShake(0, 0.0f, 0.0f);
    mCameraBox = 0;
    mIsBoxDof = 0;
}

// 0x803933F4
atn::Vector3 GameCamera::Shake::CalcOffset() const {
    atn::Vector3 offset(2.0f * mX * RANDOM_RATE() - mX, 0.7f * mY + 0.3f * mY * RANDOM_RATE(), 0.0f);
    if (mTime % 2 == 0) {
        offset = -offset;
    }
    offset *= (float)(mFrame - mTime) / mFrame;
    return offset;
}
