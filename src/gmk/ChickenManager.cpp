#include "gmk/ChickenManager.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Config.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "db/MapTable.h"

namespace gmk {

// The first one for walking chickens, the second one for running ones.
static const char* const SE_NAMES[] = {"SE_TWGIM_007", "SE_TWGIM_008"};

ChickenManager::Unit::Unit()
    : mModel(0x100, 0x20),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mDirection(0.0f, 0.0f, 0.0f),
      mPrevPosition(0.0f, 0.0f, 0.0f),
      mArea(0.0f, 0.0f, 0.0f, 0.0f),
      mSpeed(0.0f),
      mFrameCount(0),
      mTimer(0),
      mTurn(0),
      mState(0),
      mTryNum(3),
      mNearTime(0),
      mMotionStarted(false),
      mIsPlaced(false) {}

ChickenManager::Unit::~Unit() {}

ChickenManager::Unit* ChickenManager::FindNear(const Unit* unit) {
    atn::Vector3 position = unit->mPosition;
    for (int i = 0; i < mUnitNum; i++) {
        mNearPosition = mUnits[i].GetPosition();
        if (!(position == mNearPosition)) {
            if ((mNearPosition - position).GetLength() < 6.0f) {
                return &mUnits[i];
            }
        }
    }
    return 0;
}

inline void ChickenManager::Unit::UpdateDirection() {
    mDirection.x = sinf(mRotation.y);
    mDirection.z = cosf(-mRotation.y);
}

inline void ChickenManager::Unit::Turn(int range) {
    if (mTurn == 1) {
        mRotation.y += atn::math::DegreeToRadian(-1.0f * (rand() % range));
    } else {
        mRotation.y += atn::math::DegreeToRadian(rand() % range);
    }
}

inline void ChickenManager::Unit::StartTimer() {
    mTimer = rand() % 60 + 30;
}

void ChickenManager::Unit::Update() {
    switch (mState) {
    case STATE_WAIT:
        UpdateWait();
        break;
    case STATE_WALK:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.2f);
        mNearTime = 0;
        UpdateWalk();
        break;
    case STATE_RUN:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 3.0f);
        UpdateWalk();
        break;
    case STATE_FLY:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        UpdateFly();
        break;
    }
    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    mModel.UpdateLod();
    int calculate = 1;
    float distanceSq = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength();
    const atn::RenderConfig* config = atn::RenderConfig::instance_;
    // BUG: mFrameCount is never counted up, as PigeonManager does, so the half rate has no effect.
    if (distanceSq > config->mHalfMotion * config->mHalfMotion) {
        if (distanceSq > config->mNoMotion * config->mNoMotion) {
            calculate = 0;
        } else if (mFrameCount % (config->mHalfRate * 2) != 0) {
            calculate = 0;
        }
    }
    if (calculate || mState == STATE_FLY) {
        mModel.SetMatrix(matrix);
        mModel.UpdateMotion(1);
        mModel.CalcMatrixStack(0);
    } else {
        atn::Matrix3x4 inverse = atn::GetInverse(mModel.GetMatrix());
        mModel.SetMatrix(matrix);
        mModel.MoveNodeMatrices(inverse);
    }
}

void ChickenManager::Unit::PlaceRandom() {
    mState = STATE_WAIT;
    float range = sqrt(mArea.mRadius * mArea.mRadius / 2.0f);
    mPosition.x = mArea.mCenter.x + (2.0f * range * RANDOM_RATE() - range);
    mPosition.y = mArea.mCenter.y;
    mPosition.z = mArea.mCenter.z + (2.0f * range * RANDOM_RATE() - range);
    mRotation.y = atn::math::DegreeToRadian(rand() % 360);
    UpdateDirection();
    mDirection.Normalize();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    mModel.SetMotionFrame(0, 0.0f);
    mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 1, 0, 0.1f, 1);
    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_COVERAGE_RECEIVER);
    mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
    mSpeed = 0.0f;
    StartTimer();
    mMotionStarted = false;
    if (rand() % 2 == 0) {
        mTurn = 0;
    } else {
        mTurn = 1;
    }
    mFrameCount = 0;
}

void ChickenManager::Unit::UpdateWait() {
    if (!mMotionStarted) {
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 0.6f);
        mMotionStarted = true;
    }
    RunAway(PlayerManager::instance_->GetCharaTop());
    if (mTimer == 0) {
        mMotionStarted = false;
        if (rand() % 2 == 0) {
            mSpeed = 0.1f;
            StartTimer();
            mState = STATE_WALK;
            if (rand() % 2 == 0) {
                mTurn = 0;
            } else {
                mTurn = 1;
            }
        } else {
            StartTimer();
        }
        mRotation.y += atn::math::DegreeToRadian(rand() % 10 - 5);
        UpdateDirection();
    }
    mTimer--;
}

void ChickenManager::Unit::UpdateWalk() {
    atn::Vector3 position = mPosition;
    mPrevPosition = mPosition;
    position.x += mDirection.x * mSpeed;
    position.z += mDirection.z * mSpeed;
    if (GetDistance(position) > mArea.mRadius) {
        Turn(5);
        UpdateDirection();
    } else {
        mPosition = position;
    }
    const Unit* near = mManager->FindNear(this);
    if (near != 0) {
        atn::Vector3 direction;
        direction = near->GetPosition() - mPosition;
        direction.y = 0.0f;
        direction.Normalize();
        float dot = mDirection.x * direction.x + mDirection.z * direction.z;
        if (dot > cosf((float)M_PI / 4.0f)) {
            Turn(5);
            mPosition = mPrevPosition;
        }
    }
    RunAway(PlayerManager::instance_->GetCharaTop());
    if (mTimer == 0) {
        mMotionStarted = false;
        if (rand() % 2 == 0) {
            StartTimer();
            mState = STATE_WAIT;
        } else {
            mSpeed = 0.1f;
            StartTimer();
        }
        if (mTurn == 1) {
            mRotation.y += atn::math::DegreeToRadian(rand() % 15 - 15);
        } else {
            mRotation.y += atn::math::DegreeToRadian(rand() % 15);
        }
        UpdateDirection();
    }
    mTimer--;
}

void ChickenManager::Unit::UpdateFly() {
    atn::Vector3 position = mPosition;
    mPrevPosition = mPosition;
    position.x += mDirection.x * mSpeed;
    position.z += mDirection.z * mSpeed;
    if (GetDistance(position) > mArea.mRadius) {
        Turn(5);
        UpdateDirection();
    } else {
        mPosition = position;
    }
    const Unit* near = mManager->FindNear(this);
    if (near != 0) {
        atn::Vector3 direction;
        direction = near->GetPosition() - mPosition;
        direction.y = 0.0f;
        direction.Normalize();
        float dot = mDirection.x * direction.x + mDirection.z * direction.z;
        if (dot > cosf((float)M_PI / 4.0f)) {
            Turn(5);
            mPosition = mPrevPosition;
        }
    }
    const PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    RunAway(player);
    atn::Vector3 direction = player->GetPosition() - mPosition;
    direction.y = 0.0f;
    direction.Normalize();
    float dot = mDirection.x * direction.x + mDirection.z * direction.z;
    if (dot > cosf((float)M_PI / 4.0f)) {
        Turn(10);
        mPosition = mPrevPosition;
    }
    if (mTimer == 0) {
        mNearTime = 0;
        mMotionStarted = false;
        if (rand() % 2 == 0) {
            StartTimer();
            mState = STATE_WAIT;
        } else {
            mSpeed = 0.1f;
            StartTimer();
            mState = STATE_WALK;
            if (rand() % 2 == 0) {
                mTurn = 0;
            } else {
                mTurn = 1;
            }
        }
        if (mTurn == 1) {
            mRotation.y += atn::math::DegreeToRadian(rand() % 15 - 15);
        } else {
            mRotation.y += atn::math::DegreeToRadian(rand() % 15);
        }
        UpdateDirection();
    }
    mTimer--;
}

void ChickenManager::Unit::RunAway(const CharaTask* chara) {
    atn::Vector3 difference = mPosition - chara->GetPosition();
    if (mNearTime > 150 || difference.GetSquareLength() < 5.0f * 5.0f) {
        if (mState != STATE_FLY) {
            mTimer = 33;
        }
        mSpeed = 1.0f;
        mState = STATE_FLY;
        Turn(10);
        UpdateDirection();
    } else if (difference.GetSquareLength() < 15.0f * 15.0f && mState != STATE_FLY) {
        mSpeed = 0.5f;
        mState = STATE_RUN;
        mNearTime++;
    } else if (difference.GetSquareLength() < 20.0f * 20.0f && mState != STATE_FLY) {
        mSpeed = 0.3f;
        mState = STATE_RUN;
        difference.y = 0.0f;
        difference.Normalize();
        atn::Vector3 rotation = atn::GetRotationFromDirection(difference);
        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
        if (fabsf(angle) > atn::math::DegreeToRadian(5.0f)) {
            if (angle > 0.0f) {
                angle = atn::math::DegreeToRadian(5.0f);
                mTurn = 1;
            } else {
                mTurn = 0;
                angle = -atn::math::DegreeToRadian(5.0f);
            }
        }
        mDirection.Transform(atn::RotMatrixY(angle));
        mRotation.y = atan2f(mDirection.x, mDirection.z);
        mNearTime++;
    }
}

ChickenManager* ChickenManager::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) ChickenManager(parent, point);
    }
    return 0;
}

ChickenManager::ChickenManager(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point), mState2(STATE_ACTIVE), mSoundDistance(0.0f),
      mRunSoundOn(0), mRunSoundTimer(0) {
    mUnitNum = mPoint->mIntParams[0];
    mUnits.Create(mUnitNum);
    mRotation = atn::Vector3(0.0f, mPoint->mRotationY, 0.0f);
    mPosition = mPoint->mPosition;
    mArea.mCenter = mPosition;
    mArea.mRadius = mPoint->mFloatParams[0];
    mSoundDistance = 50.0f + mArea.mRadius;
    mModelRequested = false;
}

ChickenManager::~ChickenManager() {}

inline bool ChickenManager::Unit::Place() {
    if (!mIsPlaced) {
        if (!mModel.IsLoading()) {
            PlaceRandom();
            if (mManager->FindNear(this) != 0 && mTryNum > 0) {
                mTryNum--;
                return false;
            }
            mIsPlaced = true;
            return true;
        }
        return false;
    }
    return true;
}

bool ChickenManager::Query() {
    if (CheckCommonState() == 0) {
        if (!mModelRequested) {
            for (int i = 0; i < mUnitNum; i++) {
                mUnits[i].mManager = this;
                mUnits[i].mModel.LoadRequest(mModelName, 0);
                for (int j = 0; j < 3; j++) {
                    mUnits[i].mModel.LoadMotion(mMotionNo[j], mMotionName[j]);
                }
                mUnits[i].SetArea(mArea.mCenter, mArea.mRadius);
            }
            mModelRequested = true;
        }
        if (mModelRequested) {
            int isDone = 1;
            for (int i = 0; i < mUnitNum; i++) {
                if (!mUnits[i].Place()) {
                    isDone = 0;
                }
            }
            if (isDone) {
                return true;
            }
        }
    }
    return false;
}

inline void ChickenManager::PlaySE(const char* name) {
    mSound = atn::SE::Play(name, mPosition, 1.0f, 0, -1);
    mSound.FadeIn(15);
    mSound.SetSoundRange(mSoundDistance, 1);
}

void ChickenManager::Execute() {
    if (mPoint->mEnable == 0) {
        if (mSound.GetCore() != 0) {
            mSound.Stop(0, 0);
        }
        return;
    }
    if (mState2 == STATE_ACTIVE) {
        int runNum = 0;
        for (int i = 0; i < mUnitNum; i++) {
            mUnits[i].Update();
            if (mUnits[i].GetState() == Unit::STATE_RUN || mUnits[i].GetState() == Unit::STATE_FLY) {
                runNum++;
            }
        }
        if (runNum > mUnitNum / 2) {
            mRunSoundTimer = 30;
            if (mRunSoundOn == 0) {
                mSound.Stop(15, 0);
                PlaySE(SE_NAMES[1]);
                mRunSoundOn = 1;
            }
        } else {
            if (mRunSoundTimer > 0) {
                mRunSoundTimer--;
            }
            if (mRunSoundTimer == 0 && mRunSoundOn != 0) {
                mSound.Stop(15, 0);
                PlaySE(SE_NAMES[0]);
                mRunSoundOn = 0;
            }
        }
        if (mSound.GetCore() == 0) {
            PlaySE(SE_NAMES[0]);
        }
    } else if (mState2 == STATE_FAR) {
        if (mSound.GetCore() != 0) {
            mSound.Stop(0, 0);
        }
    } else if (mState2 == STATE_RESET) {
        Reset();
        mState2 = STATE_ACTIVE;
    }
    float distance = (PlayerManager::instance_->GetCharaTop()->GetPosition() - mArea.mCenter).GetLength();
    switch (mState2) {
    case STATE_ACTIVE:
        if (distance > 300.0f) {
            mState2 = STATE_FAR;
        }
        break;
    case STATE_FAR:
        if (distance <= 200.0f) {
            mState2 = STATE_RESET;
        }
        break;
    }
}

void ChickenManager::Draw() {
    if (mPoint->mEnable != 0 && mState2 == STATE_ACTIVE) {
        for (int i = 0; i < mUnitNum; i++) {
            Unit& unit = mUnits[i];
            if (Config::instance_->mDrawMap != 0) {
                unit.mModel.DrawRegister();
            }
        }
    }
}

void ChickenManager::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int motionNum = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            strcpy(mModelName, csv.GetNextCell());
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(mMotionName[motionNum], csv.GetNextCell());
            mMotionNo[motionNum] = db::GetMotionIdFromMotionName(csv.GetNextCell());
            motionNum++;
        }
    } while (csv.NextLine());
}

}  // namespace gmk
