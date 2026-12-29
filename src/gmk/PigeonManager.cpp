#include "gmk/PigeonManager.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Config.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "db/MapTable.h"

namespace gmk {

static const char* const SE_NAMES[] = {"SE_TWGIM_004", "SE_TWGIM_005"};

PigeonManager::Unit::Unit()
    : mModel(0x100, 4),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mDirection(0.0f, 0.0f, 0.0f),
      mPrevPosition(0.0f, 0.0f, 0.0f),
      mArea(0.0f, 0.0f, 0.0f, 0.0f),
      mSpeed(0.0f),
      mTimer(0),
      mTurn(0),
      mState(0),
      mMotionStarted(false),
      mIsPlaced(false),
      mTryNum(3),
      mFrameCount(0),
      mSound(),
      mUnk434(0.7f),
      mForceCalc(true) {}

PigeonManager::Unit::~Unit() {}

PigeonManager::Unit* PigeonManager::FindNear(const Unit* unit) {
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

inline void PigeonManager::Unit::UpdateDirection() {
    mDirection.x = sinf(mRotation.y);
    mDirection.z = cosf(-mRotation.y);
}

inline void PigeonManager::Unit::Turn(int range) {
    if (mTurn == 1) {
        mRotation.y += atn::math::DegreeToRadian(-1.0f * (rand() % range));
    } else {
        mRotation.y += atn::math::DegreeToRadian(rand() % range);
    }
}

inline void PigeonManager::Unit::StartTimer() {
    mTimer = rand() % 60 + 30;
}

void PigeonManager::Unit::Update() {
    switch (mState) {
    case STATE_WAIT:
        UpdateWait();
        break;
    case STATE_WALK:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        UpdateWalk();
        break;
    case STATE_FLY:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        UpdateFly();
        break;
    }
    mModel.UpdateLod();
    atn::Matrix3x4 matrix = atn::EulerMatrix(mRotation);
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    int calculate = 1;
    mFrameCount++;
    float distanceSq = (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength();
    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
    const atn::RenderConfig* config = atn::RenderConfig::instance_;
    if (distanceSq > config->mHalfMotion * config->mHalfMotion) {
        // BUG: the distance is squared, the limit is not, see ChickenManager.
        if (distanceSq > config->mNoMotion) {
            calculate = 0;
        } else if (mFrameCount % (config->mHalfRate * 2) != 0) {
            calculate = 0;
        }
    }
    if (mForceCalc || calculate || mState == STATE_FLY) {
        mModel.SetMatrix(matrix);
        mModel.UpdateMotion(1);
        mModel.CalcMatrixStack(0);
        mForceCalc = false;
    } else {
        atn::Matrix3x4 inverse = atn::GetInverse(mModel.GetMatrix());
        mModel.SetMatrix(matrix);
        mModel.MoveNodeMatrices(inverse);
    }
}

void PigeonManager::Unit::PlaceRandom() {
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
    mFrameCount = rand();
    mSpeed = 0.0f;
    StartTimer();
    mMotionStarted = false;
    if (rand() % 2 == 0) {
        mTurn = 0;
    } else {
        mTurn = 1;
    }
}

void PigeonManager::Unit::UpdateWait() {
    if (!mMotionStarted) {
        switch (rand() % 2) {
        case 0:
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.6f);
            mMotionStarted = true;
            break;
        case 1:
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT04, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.5f);
            mMotionStarted = true;
            break;
        }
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

void PigeonManager::Unit::UpdateWalk() {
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

// Moves on with the speed; stops at the world.
inline void PigeonManager::Unit::CalcFlyPosition(atn::Vector3& position) const {
    atn::Vector3 start(mPosition.x, mPosition.y, mPosition.z);
    atn::Vector3 move;
    move = mDirection * mSpeed;
    if (atn::ColliList::instance_->FindSphereHitPosition(&position, start, move, 5.0f, atn::ColliList::QUERY_NO_CHARA,
                                                         0, 0) == 0) {
        position = start;
    }
}

void PigeonManager::Unit::UpdateFly() {
    if (mTimer >= 0) {
        mTimer--;
    }
    if (mTimer < 0) {
        mSound.Stop(15, 0);
        mState = STATE_NONE;
        return;
    }
    mPrevPosition = mPosition;
    mPosition.x += mDirection.x * mSpeed;
    mPosition.y += mDirection.y * mSpeed;
    mPosition.z += mDirection.z * mSpeed;
    if (mSound.GetCore() != 0) {
        mSound.SetPosition(mPosition);
    }
    atn::Vector3 position;
    CalcFlyPosition(position);
    mPosition = position;
}

void PigeonManager::Unit::RunAway(const CharaTask* chara) {
    atn::Vector3 difference = mPosition - chara->GetPosition();
    float sqLen = difference.GetSquareLength();
    if (sqLen < 15.0f * 15.0f) {
        mSpeed = 2.0f;
        mState = STATE_FLY;
        difference.y = 15.0f;
        difference.Normalize();
        mDirection = difference;
        mRotation.y = atan2f(mDirection.x, mDirection.z);
        mTimer = 300;
        mSound = atn::SE::Play(SE_NAMES[0], mPosition, 1.0f, 0, -1);
    } else if (sqLen < 20.0f * 20.0f) {
        mSpeed = 0.5f;
        mState = STATE_WALK;
        difference.y = 0.0f;
        difference.Normalize();
        atn::Vector3 rotation = atn::GetRotationFromDirection(difference);
        float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
        if (ABS(angle) > atn::math::DegreeToRadian(5.0f)) {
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
    }
}

PigeonManager* PigeonManager::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) PigeonManager(parent, point);
    }
    return 0;
}

PigeonManager::PigeonManager(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point), mState2(STATE_ACTIVE) {
    mUnitNum = mPoint->mIntParams[0];
    mUnits.Create(mUnitNum);
    mRotation = atn::Vector3(0.0f, mPoint->mRotationY, 0.0f);
    mPosition = mPoint->mPosition;
    mArea.mCenter = mPosition;
    mArea.mRadius = mPoint->mFloatParams[0];
    mModelRequested = false;
}

PigeonManager::~PigeonManager() {
    mSound.Stop(0, 0);
}

inline bool PigeonManager::Unit::Place() {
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

bool PigeonManager::Query() {
    if (CheckCommonState() == 0) {
        if (!mModelRequested) {
            for (int i = 0; i < mUnitNum; i++) {
                mUnits[i].mManager = this;
                mUnits[i].mModel.LoadRequest(mModelName, 0);
                for (int j = 0; j < 4; j++) {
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

void PigeonManager::Execute() {
    if (mPoint->mEnable == 0) {
        return;
    }
    int activeNum = 0;
    if (mState2 == STATE_ACTIVE) {
        for (int i = 0; i < mUnitNum; i++) {
            if (mUnits[i].GetState() != Unit::STATE_NONE) {
                mUnits[i].Update();
                if (mUnits[i].GetState() != Unit::STATE_FLY) {
                    activeNum++;
                }
            }
        }
        if (PlayerManager::instance_ != 0) {
            float distance = (PlayerManager::instance_->GetCharaTop()->GetPosition() - mPosition).GetLength() -
                             mArea.mRadius;
            if (activeNum >= 2) {
                if (distance < 50.0f) {
                    if (mSound.GetCore() == 0) {
                        mSound = atn::SE::Play(SE_NAMES[1], mPosition, 1.0f, 0, -1);
                        mSound.FadeIn(30);
                    }
                } else if (distance > 80.0f) {
                    mSound.Stop(30, 0);
                }
            } else {
                mSound.Stop(30, 0);
            }
        }
    } else if (mState2 == STATE_RESET) {
        Reset();
        mState2 = STATE_ACTIVE;
    }
    float distance = (PlayerManager::instance_->GetCharaTop()->GetPosition() - mArea.mCenter).GetLength();
    switch (mState2) {
    case STATE_ACTIVE:
        if (distance > 500.0f) {
            mState2 = STATE_FAR;
        }
        break;
    case STATE_FAR:
        if (distance <= 400.0f) {
            mState2 = STATE_RESET;
        }
        break;
    }
}

void PigeonManager::Draw() {
    if (mPoint->mEnable != 0 && mState2 == STATE_ACTIVE) {
        for (int i = 0; i < mUnitNum; i++) {
            Unit& unit = mUnits[i];
            if (unit.GetState() != Unit::STATE_NONE && Config::instance_->mDrawMap != 0) {
                unit.mModel.DrawRegister();
            }
        }
    }
}

void PigeonManager::ParseFile() {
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
