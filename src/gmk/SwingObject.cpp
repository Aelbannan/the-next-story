#include "gmk/SwingObject.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Config.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/LocatorFile.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/Crc.h"
#include "atn/StringUtil.h"
#include "boost/bind.hpp"

namespace gmk {

// Path of the file of a gimmick. Inlined in SwingObjectInstance::SwingObjectInstance, the name is descriptive.
const char* GetFileName(int id) {
    static char buffer[256];
    sprintf(buffer, "/database/gimmick/gm%03d_%03d.gmk\0", id / 1000, id % 1000);
    return buffer;
}

// Constants of these helpers and of Work::Update come before those of the constructor, so they are normal functions in
// front of it. The next two are inlined in SwingObject::TurnNode, the names are descriptive.
void RotateAxis(atn::Matrix3x4& matrix, int axis, float angle) {
    switch (axis) {
    case 0:
        matrix.RotateX(angle);
        break;
    case 1:
        matrix.RotateY(angle);
        break;
    case 2:
        matrix.RotateZ(angle);
        break;
    case 3:
        matrix.RotateX(-angle);
        break;
    case 4:
        matrix.RotateY(-angle);
        break;
    case 5:
        matrix.RotateZ(-angle);
        break;
    }
}

atn::Matrix3x4 MakeAxisRotation(int axis, float angle) {
    switch (axis) {
    case 0:
        return atn::RotMatrix('x', angle);
    case 1:
        return atn::RotMatrix('y', angle);
    case 2:
        return atn::RotMatrix('z', angle);
    case 3:
        return atn::RotMatrix('x', -angle);
    case 4:
        return atn::RotMatrix('y', -angle);
    case 5:
        return atn::RotMatrix('z', -angle);
    }
    return atn::Matrix3x4::GetIdentity();
}

// The compiler inlines it by itself: it has no more than 14 statements.
void SwingObject::Work::Update(const Swing& swing) {
    float degree = (swing.mDegreeMax - swing.mDegreeMin) / mWindPowerMax * (swing.mWindPower + mWindPowerAdd);
    if (swing.mWindPower + mWindPowerAdd > mWindPowerMax) {
        degree = swing.mDegreeMax - swing.mDegreeMin;
    }
    mBaseAngle = atn::math::DegreeToRadian((swing.mDegreeMin + degree) / (100.0f / swing.mMiddleBottom)) *
             sinf(mTime + swing.mNodeTimeLag);
    mSwingAngle = atn::math::DegreeToRadian((swing.mDegreeMin + degree) * sinf(mTime));
    mTwistAngle = swing.mTwistPower *
                  atn::math::DegreeToRadian((swing.mDegreeMin + degree) * sinf(mTime + mTwistTimeLag));
    mWindAngle = (swing.mWindPower + mWindPowerAdd) * atn::math::DegreeToRadian(swing.mDegreeMax / 20.0f);
    if (mWindAngle >= atn::math::DegreeToRadian(90.0f)) {
        mWindAngle = mWindPowerMax * atn::math::DegreeToRadian(2.0f);
    }
    if (swing.mWindPower > 0.0f) {
        mWindPowerAdd = 0.5f * swing.mWindPower +
                        swing.mWindPowerRand * (1.0f - cosf(mTime / (6.0f - 0.03f * swing.mWindPower)));
    } else {
        mWindPowerAdd = 0.0f;
    }
    mTime += swing.mTimeSpeed + (swing.mWindPower + mWindPowerAdd) / (300.0f - 2.0f * swing.mWindPower);
}

// Number of an axis like "X" or "-Z", see SwingObject::Work::mAxis1. Inlined in gmk::ParseSwingFile,
// the name is descriptive.
inline int GetAxis(const char* name) {
    int axis = 0;
    if (name[0] == '-') {
        axis = 3;
        name++;
    }
    if (name[0] != 'X') {
        axis = name[0] == 'Y' ? axis + 1 : axis + 2;
    }
    return axis;
}

// Reads the file of the gimmick except for the model.
void ParseSwingFile(const char* buffer, unsigned int size, SwingObject::Swing* swings, SwingObject::Work* work,
                    atn::EfpFile* effect) {  // 0x803FDFC0, name descriptive
    atn::CsvTab csv(buffer, size);
    int swingNum = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "NODE") == 0) {
            work->mNodes[0] = atn::crc32(csv.GetNextCell());
            work->mNodes[1] = atn::crc32(csv.GetNextCell());
            work->mNodes[2] = atn::crc32(csv.GetNextCell());
        } else if (strcmp(token, "PARAM") == 0) {
            if (swingNum < 2) {
                swings[swingNum].mWindPower = atn::atof(csv.GetNextCell());
                swings[swingNum].mWindVec = atn::atof(csv.GetNextCell());
                swings[swingNum].mDegreeMin = atn::atof(csv.GetNextCell());
                swings[swingNum].mDegreeMax = atn::atof(csv.GetNextCell());
                swings[swingNum].mMiddleBottom = atn::atof(csv.GetNextCell());
                swings[swingNum].mNodeTimeLag = atn::atof(csv.GetNextCell());
                swings[swingNum].mTimeSpeed = atn::atof(csv.GetNextCell());
                swings[swingNum].mTwistPower = atn::atof(csv.GetNextCell());
                swings[swingNum].mWindPowerRand = atn::atof(csv.GetNextCell());
                swingNum++;
            }
        } else if (strcmp(token, "AXIS") == 0) {
            work->mAxis1 = GetAxis(csv.GetNextCell());
            work->mAxis2 = GetAxis(csv.GetNextCell());
        } else if (strcmp(token, "EFP") == 0) {
            effect->LoadRequest(csv.GetNextCell());
        }
    } while (csv.NextLine());
    if (swingNum < 2) {
        for (int i = swingNum; i < 2; i++) {
            swings[i] = swings[i - 1];
        }
    }
}

inline SwingObject::SwingObject(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mModel(1), mIsFarCalculated(false) {
    mState = 0;
}

SwingObject* SwingObject::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) SwingObject(parent, id, no);
    }
    return 0;
}

SwingObject* SwingObject::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        SwingObject* object = new (MEMORY_TAG_12, "", "", 0) SwingObject(parent, point->mGimmickId, point->mNo);
        if (object != 0) {
            object->SetPosition(point->mPosition);
            object->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
            object->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
        }
    }
    // BUG: the other gimmicks return the object; nothing uses it.
    return 0;
}

SwingObject::~SwingObject() {}

bool SwingObject::Query() {
    if (CheckCommonState() == 0 && !mModel.IsLoading() && !mEffect.IsLoading()) {
        mNodeMatrices[0] = mModel.GetNodeMatrixByCrc(mWork.mNodes[0]);
        mNodeMatrices[1] = mModel.GetNodeMatrixByCrc(mWork.mNodes[1]);
        mNodeMatrices[2] = mModel.GetNodeMatrixByCrc(mWork.mNodes[2]);
        if (mNodeMatrices[0] != 0 && mNodeMatrices[1] != 0 && mNodeMatrices[2] != 0) {
            mModel.SetNodeCallback(boost::bind(&SwingObject::TurnNode, this, _1, _2));
            mModel.AddCallbackNodeByCrc(mWork.mNodes[0]);
            mModel.AddCallbackNodeByCrc(mWork.mNodes[1]);
            mModel.AddCallbackNodeByCrc(mWork.mNodes[2]);
        }
        if ((mLocData & 2) != 2) {
            atn::eff::nbEffGroup(this, 1);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::EffectManager::instance_->PlayEfp(mEffect, &mModel, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mState = 1;
        mSwing = &mSwings[0];
        ApplyLightMap(&mModel);
        UpdateModelBase(mModel, 1);
        return true;
    }
    return false;
}

void SwingObject::Execute() {
    if (mId != 10042 &&
        (atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() > 300.0f * 300.0f) {
        mModel.SetLodNo(MAX(0, mModel.GetLodNum() - 1));
        if (!mIsFarCalculated) {
            UpdateModelBase(mModel, 1);
            mIsFarCalculated = true;
        }
        return;
    }
    SelectSwing();
    mWork.Update(*mSwing);
    if (mNodeMatrices[0] == 0 || mNodeMatrices[1] == 0 || mNodeMatrices[2] == 0) {
        return;
    }
    UpdateModelBase(mModel, 0);
    if (mModel.mIsVisible) {
        mModel.CalcMatrixStack(0, 0);
        mIsFarCalculated = true;
    }
}

// Inlined three times in SwingObject::TurnNode, where the caller takes the address of the rows of the second matrix.
// The name is descriptive.
inline atn::Matrix3x4 MultiplyMatrix(const Mtx a, const Mtx b) {
    atn::Matrix3x4 result;
    PSMTXConcat(a, b, result.m);
    return result;
}

void SwingObject::TurnNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node) {
    if (node.mNameCrc == mWork.mNodes[0]) {
        if (mSwing->mWindVec > 0.0f) {
            RotateAxis(*matrix, mWork.mAxis1, -mWork.mWindAngle);
        } else if (mSwing->mWindVec < 0.0f) {
            RotateAxis(*matrix, mWork.mAxis1, mWork.mWindAngle);
        }
        *matrix = MultiplyMatrix(matrix->m, MakeAxisRotation(mWork.mAxis1, -mWork.mBaseAngle).m);
    } else {
        *matrix = MultiplyMatrix(matrix->m, MakeAxisRotation(mWork.mAxis1, -mWork.mSwingAngle).m);
        *matrix = MultiplyMatrix(matrix->m, MakeAxisRotation(mWork.mAxis2, -mWork.mTwistAngle).m);
    }
}

void SwingObject::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        DrawModelBase(&mModel);
    }
}

void SwingObject::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
        }
    } while (csv.NextLine());
}

void SwingObject::ParseFileAfterLoad() {
    ParseSwingFile(mFile.GetBuffer(), mFile.GetSize(), mSwings, &mWork, &mEffect);
}

void SwingObject::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 9999, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    for (int i = 0; i < 2; i++) {
        Swing& swing = mSwings[i];
        char paramName[256];
        sprintf(paramName, "Param%d\0", i + 1);
        atn::MindowsFolder* param = child->AddFolder(paramName);
        param->AddFloat("wind_power", &swing.mWindPower, 0.0f, 100.0f, 1.0f, 0, 0);
        param->AddFloat("wind_vec", &swing.mWindVec, -1.0f, 1.0f, 1.0f, 0, 0);
        param->AddFloat("degree_min", &swing.mDegreeMin, 0.0f, 90.0f, 1.0f, 0, 0);
        param->AddFloat("degree_max", &swing.mDegreeMax, 0.0f, 90.0f, 1.0f, 0, 0);
        param->AddFloat("middle/bottom (%)", &swing.mMiddleBottom, 0.0f, 100.0f, 1.0f, 0, 0);
        param->AddFloat("node_time_lag", &swing.mNodeTimeLag, 0.0f, 99.0f, 1.0f, 0, 0);
        param->AddFloat("time_speed", &swing.mTimeSpeed, 0.0f, 99.0f, 1.0f, 0, 0);
        param->AddFloat("twist_power", &swing.mTwistPower, 0.0f, 99.0f, 0.1f, 0, 0);
        param->AddFloat("wind_power_rand", &swing.mWindPowerRand, 0.0f, 100.0f, 1.0f, 0, 0);
    }
    child->AddInt("axis1", &mWork.mAxis1, 0, 5, 1, 0, 0);
    child->AddInt("axis2", &mWork.mAxis2, 0, 5, 1, 0, 0);
}

void SwingObject::SelectSwing() {
    if ((mLocData & 1) == 1 && GameTask::instance_ != 0) {
        if (!GameTask::instance_->IsStrongWind()) {
            mState = 1;
        } else {
            mState = 2;
        }
    }
    Swing* swing = 0;
    if (mState == 2 && mSwing == &mSwings[0]) {
        swing = &mSwings[1];
    } else if (mState == 1 && mSwing == &mSwings[1]) {
        swing = &mSwings[0];
    }
    if (swing != 0 && mSwing != swing) {
        mSwing = swing;
    }
}

SwingObjectInstance::SwingObjectInstance(int id, int no, const atn::LocatorNode* locator, int flags)
    : mInstance(atn::ModelInstanceEntry::GetEntry(GetFileName(id))),
      mLoadStep(0),
      mLocator(locator),
      mNodeMatrix0(0),
      mNodeMatrix1(0),
      mNodeMatrix2(0),
      mFlags(flags) {
    mFile.LoadRequest(GetFileName(id));
}

int SwingObjectInstance::QuerySwing() {
    switch (mLoadStep) {
    case 0:
        if (mInstance.mEntry->IsLoading() || mFile.IsLoading()) {
            return 0;
        }
        ParseSwingFile(mFile.GetBuffer(), mFile.GetSize(), mSwings, &mWork, &mEffect);
        mFile.Release();
        mLoadStep = 1;
        // fall through
    case 1:
        if (mEffect.IsLoading()) {
            return 0;
        }
        mLoadStep = 2;
        mInstance.SetMatrix(mInstance.mMtx);
        if ((mFlags & FLAG_NO_SWING) != FLAG_NO_SWING || (mFlags & FLAG_NO_EFFECT) != FLAG_NO_EFFECT) {
            int nodeNum = mInstance.mEntry->mModel.GetChunk()->mNodeCount;
            mMatrices.reset(new (MEMORY_TAG_6, "", "", 0) atn::Matrix3x4[nodeNum]);
            mNodeMatrix0 = mMatrices.get() + mInstance.mEntry->mModel.GetNodeNoByCrc(mWork.mNodes[0], 0);
            mNodeMatrix1 = mMatrices.get() + mInstance.mEntry->mModel.GetNodeNoByCrc(mWork.mNodes[1], 0);
            mNodeMatrix2 = mMatrices.get() + mInstance.mEntry->mModel.GetNodeNoByCrc(mWork.mNodes[2], 0);
            mInstance.mNodeMtx = mMatrices.get();
        }
        if ((mFlags & FLAG_NO_EFFECT) != FLAG_NO_EFFECT) {
            atn::eff::nbEffGroup(this, 1);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::EffectManager::instance_->PlayEfp(mEffect, &mInstance, atn::constant::VEC3_ZERO,
                                                   atn::constant::VEC3_ZERO, 1.0f, atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mSwing = &mSwings[0];
        mWork.Update(*mSwing);
        mInstance.UpdateLod();
        CalcMatrices();
        break;
    }
    return 1;
}

void SwingObjectInstance::UpdateSwing() {
    const atn::LocatorNode* locator = mLocator;
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - locator->mPosition).GetSquareLength() >
        300.0f * 300.0f) {
        return;
    }
    mWork.Update(*mSwing);
    if (mNodeMatrix0 == 0 || mNodeMatrix1 == 0 || mNodeMatrix2 == 0) {
        return;
    }
    mInstance.UpdateLod();
    CalcMatrices();
}

void SwingObjectInstance::DrawSwing() {
    if (Config::instance_->mDrawMap != 0) {
        mInstance.AddRender(0);
    }
}

int SwingObject::ScriptTrigger(ScriptParam* param) {
    if (param != 0) {
        mState = param->mState;
    }
    return 0;
}

void SwingObject::SetScene(atn::Scene* scene) {
    mModel.SetScene(scene);
}

}  // namespace gmk
