#include "gmk/RoomLight.h"
#include "MapManager.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"

#include <math.h>
#include <string.h>

namespace gmk {

static void SetAreaCloudMap(MapArea* area, void* data) {  // 0x8041FED8, name descriptive
    RoomLight::LightParam* param = static_cast<RoomLight::LightParam*>(data);
    area->mScene.SetCloudMap(&param->mLight);
    area->mScene.mCloudTargets = param->mCloudTargets;
}

RoomLight::RoomLight(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mChangeTime(0.0f),
      mTimer(0),
      mMaxSize(0.0f, 0.0f),
      mDefSize(0.0f, 0.0f) {
    mState = 0;
    mLightParam.mLight.mCenter = atn::Vector2(0.0f, 0.0f);
    mLightParam.mLight.mSize = atn::Vector2(0.0f, 0.0f);
    mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_MUL;
    mLightParam.mCloudTargets = -1;
}

RoomLight* RoomLight::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) RoomLight(parent, id, no);
    }
    return 0;
}

RoomLight::~RoomLight() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
}

bool RoomLight::Query() {
    if (CheckCommonState() != 0) {
        mState = 1;
        return false;
    }
    return true;
}

void RoomLight::Start() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(&mLightParam.mLight);
    atn::RenderManager::instance_->GetMainScene()->mCloudTargets = mLightParam.mCloudTargets;
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mLightParam);
    if (mLocData == 0) {
        mTimer = 0;
    } else {
        mTimer = (int)mChangeTime;
    }
    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void RoomLight::Execute() {
    if (mState == 0) {
        Start();
    }
    float rate = 0.0f;
    atn::Vector2 size(0.0f, 0.0f);
    if (mState == 1) {
        if (mTimer > 0) {
            mTimer--;
        }
        if (mChangeTime > 0.0f) {
            rate = (float)mTimer / mChangeTime;
        } else {
            rate = 0.0f;
        }
        size = mDefSize;
    } else if (mState == 2) {
        if ((float)mTimer < mChangeTime) {
            mTimer++;
        }
        if (mChangeTime > 0.0f) {
            rate = (float)mTimer / mChangeTime;
        } else {
            rate = 1.0f;
        }
        size = mDefSize;
    }
    mLightParam.mLight.mCenter.x = mPosition.x;
    mLightParam.mLight.mCenter.y = mPosition.z;
    mLightParam.mLight.mSize = atn::Lerp(size, mMaxSize, rate);
    mLightParam.mLight.Update();
}

void RoomLight::Draw() {}

bool RoomLight::IsLoadingResource() {
    return mLightParam.mLight.IsLoading();
}

void RoomLight::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "TEXTURE") == 0) {
                mLightParam.mLight.LoadTexture(csv.GetNextCell());
                if (strcmp(csv.GetNextCell(), "WRAP_RELEAT") == 0) {
                    atn::Texture& tex = mLightParam.mLight.mTextures[0];
                    tex.SetWrap(1, 1);
                }
            } else if (strcmp(token, "PARAM") == 0) {
                mChangeTime = atn::atof(csv.GetNextCell());
            } else if (strcmp(token, "SIZE") == 0) {
                mMaxSize.x = atn::atof(csv.GetNextCell());
                mMaxSize.y = atn::atof(csv.GetNextCell());
            } else if (strcmp(token, "DEF_SIZE") == 0) {
                mDefSize.x = atn::atof(csv.GetNextCell());
                mDefSize.y = atn::atof(csv.GetNextCell());
            } else if (strcmp(token, "MUL") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_MUL;
            } else if (strcmp(token, "MUL2") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_MUL2;
            } else if (strcmp(token, "MUL4") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_MUL4;
            } else if (strcmp(token, "ADD") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_ADD;
            } else if (strcmp(token, "ADDBIAS") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_ADDBIAS;
            } else if (strcmp(token, "SUB") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_SUB;
            } else if (strcmp(token, "SUBBIAS") == 0) {
                mLightParam.mLight.mBlendMode = atn::CoverageMap::BLEND_SUBBIAS;
            } else if (strcmp(token, "DIRECTION") == 0) {
                float x = atn::atof(csv.GetNextCell());
                float y = atn::atof(csv.GetNextCell());
                float z = atn::atof(csv.GetNextCell());
                if (atn::Vector3(x, y, z).GetSquareLength() > 0.0001f) {
                    mLightParam.mLight.mDirection = atn::Vector3(x, y, z).GetNormalize();
                } else {
                    mLightParam.mLight.mDirection = atn::constant::VEC3_ZERO;
                }
            } else if (strcmp(token, "ROT") == 0) {
                mLightParam.mLight.mAngle = atn::atof(csv.GetNextCell());
                mLightParam.mLight.mAngleSpeed = atn::atof(csv.GetNextCell());
            } else if (strcmp(token, "SPEED") == 0) {
                float x = atn::atof(csv.GetNextCell());
                float y = atn::atof(csv.GetNextCell());
                mLightParam.mLight.mSpeed = atn::Vector2(x, y);
            } else if (strcmp(token, "BACKGROUND") == 0) {
                mLightParam.mCloudTargets = 2;
            }
        }
    } while (csv.NextLine());
}

int RoomLight::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    SetGimmickState(param->mState);
    return mState;
}

void RoomLight::SetMindows(atn::MindowsFolder* parent) {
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
    // BUG: the first entry changes mMaxSize too, mDefSize is meant.
    folder->AddVector2("MinSize", &mMaxSize, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector2("MaxSize", &mMaxSize, -9999.0f, 9999.0f, 0.25f, 0, 0);
}

}  // namespace gmk
