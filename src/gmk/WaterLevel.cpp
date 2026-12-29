#include "gmk/WaterLevel.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Frustum.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

#include <float.h>
#include <math.h>
#include <string.h>

namespace gmk {

WaterLevel* WaterLevel::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) WaterLevel(parent, id, no);
    }
    return 0;
}

WaterLevel::~WaterLevel() {}

bool WaterLevel::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        mColli.SetOwner(this);
        mColli.SetAttributeId(26);
        return true;
    }
    return false;
}

void WaterLevel::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mBasePosition = mPosition;
    ScriptParam param(1);
    ScriptTrigger(&param);
}

void WaterLevel::Execute() {
    if (mState == 0) {
        Start();
    }
    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    UpdateColli();

    if (mHasReflectPlane != 0 && mReflectPlaneNode != -1) {
        atn::Scene* scene = atn::RenderManager::Order()->FindScene(mModel.GetBoundSphere());
        if (scene != 0) {
            atn::Plane2 plane;
            plane.mNormal = mReflectPlaneNormal;
            plane.mDistance = mReflectPlaneDistance;
            const atn::Matrix3x4* nodeMtx = mModel.GetNodeMatrix(mReflectPlaneNode);
            atn::Matrix3x4 invTrans = atn::GetInverse(*nodeMtx);
            invTrans.Transpose();
            if (!(atn::Abs(plane.mNormal.GetSquareLength()) < FLT_EPSILON)) {
                plane.mNormal.Normalize();
            }
            plane.mNormal.Transform(invTrans);
            if (!(atn::Abs(plane.mNormal.GetSquareLength()) < FLT_EPSILON)) {
                plane.mNormal.Normalize();
            }
            atn::Vector3 trans = nodeMtx->GetTranslation();
            plane.mDistance = -plane.mNormal.Dot(trans);
            scene->SetReflect(0);
            scene->SetReflectPlane(plane);
        }
    }
}

void WaterLevel::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool WaterLevel::IsLoadingResource() {
    if (mModel.IsLoading()) {
        return true;
    }
    return mEfp.IsLoading() != 0;
}

void WaterLevel::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char* token;
    char name[256];
    do {
        token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
                ReadModelAttributes(&mModel, &csv);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                strcpy(name, csv.GetNextCell());
                mModel.AddLod(name, 0, atn::atof(csv.GetNextCell()));
            } else if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "MOTION") == 0) {
                strcpy(name, csv.GetNextCell());
                mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
            }
        }
    } while (csv.NextLine());
}

void WaterLevel::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char* token;
    do {
        token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "COLLI_BOX") == 0) {
                mColliBoxOffsetX = atn::atof(csv.GetNextCell());
                mColliBoxOffsetY = atn::atof(csv.GetNextCell());
                mColliBoxOffsetZ = atn::atof(csv.GetNextCell());
                mColliBoxRotationX = atn::atof(csv.GetNextCell());
                mColliBoxRotationY = atn::atof(csv.GetNextCell());
                mColliBoxRotationZ = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.x = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.y = atn::atof(csv.GetNextCell());
                mColliBoxHalfSize.z = atn::atof(csv.GetNextCell());
            } else if (strcmp(token, "REFLECT_PLANE") == 0) {
                mHasReflectPlane = 1;
                mReflectPlaneNormal.x = atn::atof(csv.GetNextCell());
                mReflectPlaneNormal.y = atn::atof(csv.GetNextCell());
                mReflectPlaneNormal.z = atn::atof(csv.GetNextCell());
                mReflectPlaneDistance = atn::atof(csv.GetNextCell());
                mReflectPlaneNode = mModel.GetNodeNoByName(csv.GetNextCell(), 0);
            }
        }
    } while (csv.NextLine());
}

int WaterLevel::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < 0 || mState > 3) {
        mState = 0;
    }
    if (mState == 2) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 0, 0.1f, 1);
        atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
    }
    return mState;
}

void WaterLevel::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

void WaterLevel::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("isShow", &mVisible, 0, 0);
    folder->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(folder);
}

atn::Model* WaterLevel::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
