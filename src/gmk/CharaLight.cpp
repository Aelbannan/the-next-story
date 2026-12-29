#include "gmk/CharaLight.h"
#include "EnemyManager.h"
#include "MapManager.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"

#include <boost/lambda/lambda.hpp>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace gmk {

static void SetAreaCloudMap(MapArea* area, void* data) {  // 0x804225E0, name descriptive
    area->mScene.SetCloudMap(static_cast<atn::CoverageMap*>(data));
    area->mScene.mCloudTargets = -1;
}

CharaLight* CharaLight::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) CharaLight(parent, point);
    }
    return 0;
}

CharaLight::CharaLight(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mPoint(point),
      mChara(0),
      mTimer(0),
      mFlickerAngle(0.0f),
      mPrevSize(0.0f, 0.0f),
      mSize(0.0f, 0.0f) {
    mState = 0;
    mLight.mCenter = atn::Vector2(0.0f, 0.0f);
    mLight.mSize = atn::Vector2(0.0f, 0.0f);
    mLight.mDirection = atn::Vector3(0.0f, -1.0f, 0.0f);
    mLight.mBlendMode = atn::CoverageMap::BLEND_MUL;
}

CharaLight::~CharaLight() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
    if (MapManager::instance_ != 0) {
        MapManager::instance_->ForEachArea(SetAreaCloudMap, 0);
    }
}

bool CharaLight::Query() {
    if (CheckCommonState() != 0) {
        mState = 0;
        return false;
    }
    return true;
}

void CharaLight::Start() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(&mLight);
    atn::Scene* scene = atn::RenderManager::instance_->GetMainScene();
    scene->mCloudTargets = -1;
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mLight);
    switch (mPoint->mIntParams[0]) {
    case 0:
        mChara = PlayerManager::instance_->GetCharaTop();
        break;
    case 1:
        mChara = NpcManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
        break;
    case 2:
        mChara = EnemyManager::instance_->FindByScriptId(mPoint->mIntParams[1]);
        break;
    case 3:
        int id = mPoint->mIntParams[1];
        mChara = PlayerManager::instance_->FindByScriptId(id);
        break;
    }
    mPosition = mPoint->mPosition;
    mRotation = atn::Vector3(0.0f, mPoint->mRotationY, 0.0f);
    mLight.mCenter.x = mPosition.x;
    mLight.mCenter.y = mPosition.z;
    ScriptParam param(1);
    ScriptTrigger(&param);
}

void CharaLight::Execute() {
    if (mState == 0) {
        Start();
    }
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mLight);
    mFlickerAngle += atn::math::DegreeToRadian(5.0f);
    mFlickerAngle = atn::NormalizeAngle(mFlickerAngle);
    if (mState == 1) {
        mLight.mSize = atn::constant::VEC2_ZERO;
    } else if (mState >= 2) {
        int index = mState - 2;
        if (0 <= index && index < 5) {
            if ((float)mTimer < mStateParam[index].mChangeTime) {
                mTimer++;
            }
            float rate;
            if (mStateParam[index].mChangeTime > 0.0f) {
                rate = (float)mTimer / mStateParam[index].mChangeTime;
            } else {
                rate = 1.0f;
            }
            mLight.mSize = atn::Lerp(mPrevSize, mSize, rate);
            mLight.mSize.x = MAX(1.0f, mLight.mSize.x + 10.0f * atn::math::Sin(mFlickerAngle));
            mLight.mSize.y = MAX(1.0f, mLight.mSize.y + 10.0f * atn::math::Sin(mFlickerAngle));
        }
    }
    if (mChara != 0) {
        mLight.mCenter.x = mChara->GetPosition().x;
        mLight.mCenter.y = mChara->GetPosition().z;
        mLight.mDirection = atn::Vector3(0.0f, 0.0f, 0.0f);
    } else {
        mLight.mCenter.x = mPosition.x;
        mLight.mCenter.y = mPosition.z;
        mLight.mDirection = atn::Vector3(0.0f, 0.0f, 0.0f);
    }
}

void CharaLight::Draw() {}

bool CharaLight::IsLoadingResource() {
    return mLight.IsLoading();
}

void CharaLight::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "TEXTURE") == 0) {
                mLight.LoadTexture(csv.GetNextCell());
            } else if (strcmp(token, "PARAM") == 0) {
                int index = atn::atoi(csv.GetNextCell()) - 2;
                if (0 <= index && index < 5) {
                    mStateParam[index].mChangeTime = atn::atof(csv.GetNextCell());
                    mStateParam[index].mSize.x = atn::atof(csv.GetNextCell());
                    mStateParam[index].mSize.y = atn::atof(csv.GetNextCell());
                }
            }
        }
    } while (csv.NextLine());
}

int CharaLight::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mState == param->mState) {
        return 0;
    }
    SetGimmickState(param->mState);
    return mState;
}

void CharaLight::SetGimmickState(int state) {
    mTimer = 0;
    mPrevSize = mLight.mSize;
    if (state >= 2) {
        mSize = mStateParam[state - 2].mSize;
    }
    mState = state;
}

bool CharaLight::IsActive() {
    return mState >= 2 && mPoint->mEnable != 0;
}

void CharaLight::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    atn::MindowsFolder* current = folder->AddFolder("CurrentParam");
    current->AddFloat("SizeX", &mSize.x, 0.0f, 10000.0f, 1.0f, 0, 0);
    current->AddFloat("SizeZ", &mSize.y, 0.0f, 10000.0f, 1.0f, 0, 0);
    for (int i = 0; i < 5; i++) {
        sprintf(name, "StateParam:%d", i + 2);
        atn::MindowsFolder* stateFolder = folder->AddFolder(name);
        stateFolder->AddFloat("SizeX", &mStateParam[i].mSize.x, 0.0f, 10000.0f, 1.0f, 0, 0);
        stateFolder->AddFloat("SizeZ", &mStateParam[i].mSize.y, 0.0f, 10000.0f, 1.0f, 0, 0);
    }
}

}  // namespace gmk
