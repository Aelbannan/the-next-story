#include "gmk/FlyObjManager.h"

#include <math.h>
#include <string.h>
#include <wchar.h>

#include "Config.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "PopupTask.h"
#include "Random.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

namespace gmk {

FlyObjManager::Unit::Unit()
    : mColliRadius(3.0f),
      mModel(8, 32),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mVelocity(0.0f, 0.0f, 1.0f) {
    mColli.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT);
    Reset(mPosition, mVelocity);
}

FlyObjManager::Unit::~Unit() {}

void FlyObjManager::Unit::Update() {
    if (mState <= STATE_SIT) {
        return;
    }
    if (mState == STATE_FLY) {
        mPosition += mVelocity;
        mRotation = atn::GetRotationFromDirection(mVelocity);
    } else if (mState == STATE_FALL) {
        mFallTimer--;
        if (mFallTimer < 0) {
            return;
        }
        mPosition += atn::Vector3(0.0f, -2.0f, 0.0f);
        mRotation = atn::Vector3(0.0f, 0.0f, 0.0f);
        mRotation.x = M_PI / 2;
    }

    mModel.UpdateLod();
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    matrix.PreMultiply(atn::EulerMatrix(mRotation));
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    mModel.SetMatrix(matrix);
    mModel.CalcMatrixStack(0);
    mModel.UpdateMotion(1);
    atn::Sphere shape;
    atn::Vector3 center = GetPosition();
    shape.mCenter = center;
    shape.mRadius = mColliRadius;
    mColli.SetShape(shape);
}

void FlyObjManager::Unit::Start() {
    mState = STATE_FLY;
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 1, 1, 0.1f, 1);
    mModel.SetMotionSpeed(0, 1.0f);
    float endFrame = mModel.GetMotionEndFrame(0);
    mModel.SetMotionFrame(0, GetRandom(0.0f, endFrame - 1.0f));
}

FlyObjManager* FlyObjManager::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) FlyObjManager(parent, point);
    }
    return 0;
}

FlyObjManager::FlyObjManager(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mColliRadius(3.0f),
      mPoint(point),
      mLoadStep(0),
      mFlyState(0) {
    mUnitNum = point->mIntParams[0];
    mUnits.Create(mUnitNum);
    mRadius = mPoint->mFloatParams[0];
    mPosition = mPoint->mPosition;
    atn::Matrix3x4 mtx = atn::RotMatrixY(mPoint->mRotationY);
    mVelocity = mtx * atn::Vector3(0.0f, 0.0f, 1.0f);
    mVelocity.y = mPoint->mFloatParams[2];
    mVelocity.Normalize();
    mVelocity *= mPoint->mFloatParams[1];
}

FlyObjManager::~FlyObjManager() {}

bool FlyObjManager::Query() {
    if (mLoadStep == 0) {
        if (CheckCommonState() == 0) {
            for (unsigned int i = 0; i < mUnitNum; i++) {
                mUnits[i].mOwner = this;
                mUnits[i].mModel.LoadRequest(mModelName, 0);
                for (int j = 0; j < 2; j++) {
                    mUnits[i].mModel.LoadMotion(db::GetMotionIdFromMotionName(mMotionName[j]), mMotionFile[j]);
                }
            }
            mLoadStep = 1;
        }
    } else if (mLoadStep == 1) {
        for (unsigned int i = 0; i < mUnitNum; i++) {
            if (mUnits[i].IsLoading()) {
                return false;
            }
        }
        mLoadStep = 2;
    } else if (mLoadStep == 2) {
        for (unsigned int i = 0; i < mUnitNum; i++) {
            mUnits[i].mColliRadius = mColliRadius;
        }
        mFlyState = 1;
        return true;
    }
    return false;
}

void FlyObjManager::Execute() {
    if (mPoint->mEnable != 0 && mFlyState == 3) {
        for (unsigned int i = 0; i < mUnitNum; i++) {
            mUnits[i].Update();
        }
    }
}

void FlyObjManager::Draw() {
    if (mPoint->mEnable != 0 && mFlyState == 3) {
        for (unsigned int i = 0; i < mUnitNum; i++) {
            Unit& unit = mUnits[i];
            if (unit.mState <= Unit::STATE_SIT) {
                continue;
            }
            if (unit.mState == Unit::STATE_FALL && unit.mFallTimer < 0) {
                continue;
            }
            if (Config::instance_->mDrawMap != 0) {
                unit.mModel.DrawRegister();
            }
        }
    }
}

void FlyObjManager::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int motionCount = 0;
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                strcpy(mModelName, csv.GetNextCell());
            } else if (strcmp(token, "MOTION") == 0) {
                strcpy(mMotionFile[motionCount], csv.GetNextCell());
                strcpy(mMotionName[motionCount], csv.GetNextCell());
                motionCount++;
            } else if (strcmp(token, "COLLI_RADIUS") == 0) {
                mColliRadius = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

int FlyObjManager::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 0:
    case 1:
        for (unsigned int i = 0; i < mUnitNum; i++) {
            mUnits[i].Reset(mPosition, mVelocity);
        }
        break;
    case 2:
        for (unsigned int i = 0; i < mUnitNum; i++) {
            atn::Vector3 pos(GetRandom(-1.0f, 1.0f), GetRandom(-1.0f, 1.0f), GetRandom(-1.0f, 1.0f));
            pos.Normalize();
            pos *= GetRandom(0.0f, mRadius);
            pos += mPosition;
            mUnits[i].Reset(pos, mVelocity);
            mUnits[i].Start();
        }
        param->mState = 3;
        break;
    }
    mFlyState = param->mState;
    return mFlyState;
}

int FlyObjManager::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    float minDist = 10000000000000000.0f;
    int nearest = -1;
    for (int i = 0; i < mUnitNum; i++) {
        atn::Vector3 diff = param->mPosition - mUnits[i].mPosition;
        if (diff.GetSquareLength() < minDist) {
            minDist = diff.GetSquareLength();
            nearest = i;
        }
    }
    if (nearest >= 0 && nearest < mUnitNum) {
        Unit& unit = mUnits[nearest];
        unit.mState = Unit::STATE_FALL;
        unit.mModel.SetActiveSetNum(1);
        unit.mModel.SetMotionWeight(0, 1.0f);
        unit.mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 1, 0.1f, 1);
        unit.mModel.SetMotionSpeed(0, 1.0f);
        unit.mFallTimer = 60;
        Inventory::instance_->AddExp(0, 1, 0, 0, 1.0f);
        int bonus;
        int exp;
        exp = 0;
        bonus = 0;
        Inventory::CalcReward(exp, bonus, 1, 0, 0, 1.0f);
        if (PopupTask::instance_ != 0) {
            wchar_t text[32];
            swprintf(text, 32, L"%d", exp);
            PopupTask::instance_->AddPopup(PopupTask::TYPE_EXP, text, unit.mPosition, 0, 0, 1, false, 0, 0,
                                           PopupTask::SIZE_NORMAL, -1, -1);
        }
    }
    return 0;
}

}  // namespace gmk
