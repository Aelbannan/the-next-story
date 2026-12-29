#include "gmk/Bat.h"
#include "Config.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/Vector2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace gmk {

Bat* Bat::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Bat(parent, point);
    }
    return 0;
}

Bat::~Bat() {}

bool Bat::Query() {
    if (!IsLoading()) {
        Reset();
        return true;
    }
    return false;
}

void Bat::Execute() {
    int i;
    for (i = 0; i < mNum; i++) {
        (this->*mUnits[i].mFunc)(i);
    }
    if (mIsStarted == 1) {
        if (mStartTimer > 0) {
            if (--mStartTimer > 0) {
                return;
            }
        }
        atn::Vector3 playerPos = PlayerManager::instance_->GetCharaTop()->GetPosition();
        int nearest = -1;
        for (i = 0; i < mNum; i++) {
            if (mUnits[i].mState == Unit::STATE_WAIT) {
                if (nearest == -1) {
                    nearest = i;
                } else {
                    atn::Vector3 posA;
                    atn::Vector3 posB;
                    posA = mPosition + mUnits[nearest].mOffset;
                    posB = mPosition + mUnits[i].mOffset;
                    if ((playerPos - posA).GetSquareLength() > (playerPos - posB).GetSquareLength()) {
                        nearest = i;
                    }
                }
            }
        }
        if (nearest != -1) {
            mUnits[nearest].mStartOffset = mUnits[nearest].mOffset;
            mUnits[nearest].mRate = 0.0f;
            mUnits[nearest].mState = Unit::STATE_FIRST_FLIGHT;
            mUnits[nearest].mFunc = &Bat::UpdateFirstFlight;
            mUnits[nearest].mModel.SetMotion(0, 1, 1.0f, 1, 0, 0.1f, 1);
        }
    }
    if (GameTask::instance_->GetLocalFlag(0) == 1 && mIsStarted == 0) {
        ScriptTrigger(0);
    }
    for (int j = 0; j < mNum; j++) {
        mUnits[j].mModel.UpdateLod();
        if (mUnits[j].mState != Unit::STATE_WAIT) {
            atn::Matrix3x4 matrix;
            matrix = atn::constant::MTX34_IDENTITY;
            matrix.PreMultiply(atn::EulerMatrix(mRotation + mUnits[j].mRotation));
            matrix.SetTranslation(mPosition + mUnits[j].mOffset);
            mUnits[j].mModel.SetMatrix(matrix);
            mUnits[j].mModel.UpdateMotion(1);
            mUnits[j].mModel.CalcMatrixStack(0);
        }
    }
}

void Bat::Draw() {
    for (int i = 0; i < mNum; i++) {
        Unit& unit = mUnits[i];
        if (unit.mState != Unit::STATE_GONE && Config::instance_->mDrawMap != 0) {
            DrawModel(&unit.mModel);
        }
    }
}

inline void Bat::UpdateModel(int index) {
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    matrix.PreMultiply(atn::EulerMatrix(mRotation + mUnits[index].mRotation));
    matrix.SetTranslation(mPosition + mUnits[index].mOffset);
    mUnits[index].mModel.SetMatrix(matrix);
    mUnits[index].mModel.UpdateMotion(1);
    mUnits[index].mModel.CalcMatrixStack(0);
}

void Bat::Reset() {
    mIsStarted = 0;
    mStartTimer = mStartDelay;
    for (int i = 0; i < mNum; i++) {
        mUnits[i].mFunc = &Bat::UpdateWait;
        mUnits[i].mModel.SetActiveSetNum(1);
        mUnits[i].mModel.SetMotionWeight(0, 1.0f);
        mUnits[i].mModel.SetMotionSpeed(0, 1.2f);
        mUnits[i].mModel.SetMotion(0, 0, 1.0f, 1, 0, 0.1f, 1);
        mUnits[i].mModel.SetMotionFrame(0, mUnits[i].mModel.GetMotionEndFrame(0));
        mUnits[i].mOffset.Set(40.0f * RANDOM_RATE() - 20.0f, 0.0f, 40.0f * RANDOM_RATE() - 20.0f);
        mUnits[i].mRotation.Set(0.0f, 0.0f, 0.0f);
        mUnits[i].mState = Unit::STATE_WAIT;
        mUnits[i].mModel.UpdateLod();
        UpdateModel(i);
    }
}

void Bat::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char modelName[256];
    char motionName0[256];
    char motionName1[256];
    int i;

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                char* cell = csv.GetNextCell();
                memcpy(modelName, cell, strlen(cell) + 1);
            }
            if (strcmp(token, "MOTION") == 0) {
                char* cell = csv.GetNextCell();
                memcpy(motionName0, cell, strlen(cell) + 1);
                cell = csv.GetNextCell();
                memcpy(motionName1, cell, strlen(cell) + 1);
            }
            if (strcmp(token, "NUM") == 0) {
                mNum = atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());

    mUnits.Create(mNum);
    for (i = 0; i < mNum; i++) {
        mUnits[i].mModel.LoadRequest(modelName, 0);
        mUnits[i].mModel.LoadMotion(0, motionName0);
        mUnits[i].mModel.LoadMotion(1, motionName1);
    }
}

int Bat::ScriptTrigger(ScriptParam* param) {
    for (int i = 0; i < mNum; i++) {
        CalcFlight(i);
    }
    mIsStarted = 1;
    return 0;
}

void Bat::UpdateEnd(int index) {}

void Bat::UpdateWait(int index) {}

inline void Bat::StartNext(int index) {
    mUnits[index].mStartOffset = mUnits[index].mOffset;
    mUnits[index].mControlVector = mUnits[index].mEndVector - mUnits[index].mControlVector;
    mUnits[index].mControlVector.x *= 0.6f + 0.8f * RANDOM_RATE();
    mUnits[index].mControlVector.z *= 0.6f + 0.8f * RANDOM_RATE();
    mUnits[index].mControlVector.Normalize();
    mUnits[index].mControlVector *= 80.0f;
    mUnits[index].mControlVector.y += 50.0f;
    mUnits[index].mEndVector = mUnits[index].mControlVector * 2.0f;
    mUnits[index].mEndVector.y += 30.0f;
    mUnits[index].mRate = 0.0f;
    mUnits[index].mState = Unit::STATE_SECOND_FLIGHT;
    mUnits[index].mFunc = &Bat::UpdateSecondFlight;
    mUnits[index].mRateStep = 2.5f / mUnits[index].mEndVector.GetLength();
    mUnits[index].mModel.SetMotion(0, 1, 1.0f, 1, 0, 0.1f, 1);
}

void Bat::UpdateFirstFlight(int index) {
    mUnits[index].mRateStep = 2.5f / mUnits[index].mEndVector.GetLength();
    atn::Vector3 p0 = mUnits[index].mStartOffset;
    atn::Vector3 p1 = mUnits[index].mStartOffset + mUnits[index].mControlVector;
    atn::Vector3 p2 = mUnits[index].mStartOffset + mUnits[index].mEndVector;
    mUnits[index].mRate += mUnits[index].mRateStep;
    float t = mUnits[index].mRate;
    mUnits[index].mOffset = ((1.0f - t) * (1.0f - t)) * p0 + (2.0f * t * (1.0f - t)) * p1 + (t * t) * p2;
    if (t >= 1.0f) {
        StartNext(index);
    }
}

void Bat::UpdateSecondFlight(int index) {
    mUnits[index].mRateStep = 2.5f / mUnits[index].mEndVector.GetLength();
    atn::Vector3 p0 = mUnits[index].mStartOffset;
    atn::Vector3 p1 = mUnits[index].mStartOffset + mUnits[index].mControlVector;
    atn::Vector3 p2 = mUnits[index].mStartOffset + mUnits[index].mEndVector;
    mUnits[index].mRate += mUnits[index].mRateStep;
    float t = mUnits[index].mRate;
    mUnits[index].mOffset = ((1.0f - t) * (1.0f - t)) * p0 + (2.0f * t * (1.0f - t)) * p1 + (t * t) * p2;
    if (t >= 1.0f) {
        mUnits[index].mState = Unit::STATE_GONE;
        mUnits[index].mFunc = &Bat::UpdateEnd;
    }
}

void Bat::CalcFlight(int index) {
    mUnits[index].mStartOffset = mUnits[index].mOffset;
    mUnits[index].mAngleRand = atn::math::DegreeToRadian(20.0f * RANDOM_RATE() - 10.0f);
    mUnits[index].mHeightRand = 10.0f * RANDOM_RATE();

    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 pos;
    pos = player->GetPosition();
    float height = 25.0f + player->GetPosition().y;
    mUnits[index].mControlVector = pos - (mPosition + mUnits[index].mOffset);
    mUnits[index].mControlVector *= 0.4f;
    mUnits[index].mControlVector.y = pos.y - mPosition.y;
    mUnits[index].mControlVector.x += 3.0f * mUnits[index].mAngleRand;
    mUnits[index].mControlVector.y += height / 2.5f + mUnits[index].mHeightRand;
    mUnits[index].mControlVector.z += 3.0f * mUnits[index].mAngleRand;

    atn::Vector2 dir(atn::math::Sin(mRotation.y), atn::math::Cos(mRotation.y));
    float len = mUnits[index].mControlVector.GetLength();
    mUnits[index].mControlVector.x = 0.5f * mUnits[index].mControlVector.x + 0.5f * (dir.x * len);
    mUnits[index].mControlVector.z = 0.5f * mUnits[index].mControlVector.z + 0.5f * (dir.y * len);

    pos = player->GetPosition();
    pos.y += height + mUnits[index].mHeightRand;
    mUnits[index].mEndVector = pos - (mPosition + mUnits[index].mStartOffset);

    mUnits[index].mEndVector.x =
        mUnits[index].mEndVector.x * atn::math::Cos(mUnits[index].mAngleRand) -
        mUnits[index].mEndVector.z * atn::math::Sin(mUnits[index].mAngleRand);
    // BUG: the x that is already turned is used, the old one is meant.
    mUnits[index].mEndVector.z =
        mUnits[index].mEndVector.z * atn::math::Cos(mUnits[index].mAngleRand) +
        mUnits[index].mEndVector.x * atn::math::Sin(mUnits[index].mAngleRand);

    dir.Set(mUnits[index].mEndVector.x, mUnits[index].mEndVector.z);
    if (dir.x * dir.x + dir.y * dir.y < 0.1f) {
        mUnits[index].mEndVector.x *= 10.0f;
        mUnits[index].mEndVector.z *= 10.0f;
    }

    float inv = 1.0f / dir.GetLength();
    dir.x *= inv;
    dir.y *= inv;
    mUnits[index].mEndVector.x += 10.0f * dir.x;
    mUnits[index].mEndVector.z += 10.0f * dir.y;

    atn::Vector2 forward(atn::math::Sin(mRotation.y), atn::math::Cos(mRotation.y));
    if (dir.Dot(forward) < 0.0f) {
        mUnits[index].mEndVector.x *= -1.0f;
        mUnits[index].mEndVector.z *= -1.0f;
    }
}

}  // namespace gmk
