#include "gmk/Fireworks.h"
#include "Config.h"
#include "MapManager.h"
#include "MemoryTag.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"

#include <stdlib.h>
#include <string.h>

static float sGrowRate = 0.1f;  // 0x8087DF90, name descriptive: part of the way to the new size in one frame

namespace gmk {

static void SetAreaCloudMap(MapArea* area, void* data) {  // 0x8041CD24, name descriptive
    area->mScene.SetCloudMap((atn::CoverageMap*)data);
    area->mScene.mCloudTargets = -1;
}

Fireworks* Fireworks::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Fireworks(parent, id, no);
    }
    return 0;
}

Fireworks::Fireworks(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mExplodeOffsetX(0.0f),
      mExplodeOffsetY(0.0f),
      mExplodeOffsetZ(0.0f),
      mExplodeRangeX(0.0f),
      mExplodeRangeY(0.0f),
      mExplodeRangeZ(0.0f),
      mExplodeDelay(60),
      mExplodeTimer(0),
      mLaunchNum(-1),
      mLaunchCount(0),
      mLaunchInterval(300),
      mLaunchIntervalRand(0),
      mLaunchTimer(0),
      mLight("common/fireworks.texture") {
    mState = 0;
    mLight.mCenter = atn::Vector2(0.0f, 0.0f);
    mLight.mSize = atn::Vector2(0.0f, 0.0f);
    mLight.mBlendMode = atn::CoverageMap::BLEND_MUL2;
}

Fireworks::~Fireworks() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
    if (MapManager::instance_ != 0) {
        MapManager::instance_->ForEachArea(SetAreaCloudMap, 0);
    }
}

bool Fireworks::Query() {
    if (mLight.IsLoading() || CheckCommonState() != 0) {
        mState = 1;
        return false;
    }
    return true;
}

void Fireworks::Start() {
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(&mLight);
    atn::Scene* scene = atn::RenderManager::instance_->GetMainScene();
    scene->mCloudTargets = -1;
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mLight);
    ScriptParam param(mLocData + 1);
    ScriptTrigger(&param);
}

void Fireworks::Execute() {
    if (mState == 0) {
        Start();
    }
    MapManager::instance_->ForEachArea(SetAreaCloudMap, &mLight);

    float lightSize = 0.0f;
    for (int i = mLights.size() - 1; i >= 0; i--) {
        if (mLights[i].mDelay > 0) {
            mLights[i].mDelay--;
        } else {
            mLights[i].mDuration--;
            if (mLights[i].mDuration > 0) {
                lightSize += mLights[i].mSize;
            } else {
                mLights.erase(&mLights[i]);
            }
        }
    }

    float size = mLight.mSize.x;
    float diff = lightSize - size;
    if (lightSize != size) {
        size += diff * sGrowRate;
    }
    mLight.mSize = atn::Vector2(size, size);

    if (mExplodeTimer > 0) {
        mExplodeTimer--;
        if (mExplodeTimer <= 0) {
            mExplodeTimer = 0;
            int idx = -1;
            if (mState == 2) {
                idx = rand() % 6;
            } else if (mState >= 3) {
                idx = mState - 3;
            }
            if (idx >= 0) {
                atn::Vector3 pos(mPosition.x + mExplodeOffsetX, mPosition.y + mExplodeOffsetY,
                                 mPosition.z + mExplodeOffsetZ);
                pos.x += mExplodeRangeX * RANDOM_RATE() - mExplodeRangeX / 2.0f;
                pos.y += mExplodeRangeY * RANDOM_RATE() - mExplodeRangeY / 2.0f;
                pos.z += mExplodeRangeZ * RANDOM_RATE() - mExplodeRangeZ / 2.0f;
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mEfp[idx], pos, mRotation, mScale.x);
                atn::SE::Play(mSe[idx].c_str(), 1.0f, 0, -1);
                mLight.mCenter = atn::Vector2(pos.x, pos.z);
                if (!mLights.full()) {
                    mLights.push_back(mEfpLight[idx]);
                }
            }
        }
    } else {
        if (mLaunchTimer > 0) {
            mLaunchTimer--;
        }
        if (mLaunchTimer <= 0 && mState > 1) {
            mLaunchTimer = 0;
            bool launch = true;
            if (mLaunchNum > 0) {
                // BUG: mLaunchCount is never set to mLaunchNum, so with a number nothing is launched.
                mLaunchCount--;
            }
            if (mLaunchNum > 0 && mLaunchCount <= 0) {
                launch = false;
            }
            if (launch) {
                mLaunchTimer = mLaunchInterval;
                if (mLaunchIntervalRand > 0) {
                    mLaunchTimer += (rand() % mLaunchIntervalRand) - (mLaunchIntervalRand / 2);
                }
                mExplodeTimer = mExplodeDelay;
            }
        }
    }
}

void Fireworks::Draw() {
    if (Config::instance_->mDrawGimmickName != 0) {
        DrawName();
    }
}

bool Fireworks::IsLoadingResource() {
    for (int i = 0; i < 6; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return false;
}

void Fireworks::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char buf[256];
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "EFP") == 0) {
                strcpy(buf, csv.GetNextCell());
                int idx = atoi(csv.GetNextCell());
                mEfp[idx].LoadRequest(buf);
            } else if (strcmp(token, "EFPLIGHT") == 0) {
                int idx = atoi(csv.GetNextCell());
                int delay = atoi(csv.GetNextCell());
                float size = atn::atof(csv.GetNextCell());
                int duration = atoi(csv.GetNextCell());
                mEfpLight[idx].mDelay = delay;
                mEfpLight[idx].mSize = size;
                mEfpLight[idx].mDuration = duration;
            } else if (strcmp(token, "SE") == 0) {
                strcpy(buf, csv.GetNextCell());
                int idx = atoi(csv.GetNextCell());
                mSe[idx] = buf;
            } else if (strcmp(token, "LAUNCH") == 0) {
                mLaunchNum = atoi(csv.GetNextCell());
                mLaunchInterval = atoi(csv.GetNextCell());
                mLaunchIntervalRand = atoi(csv.GetNextCell());
            } else if (strcmp(token, "EXPLODE") == 0) {
                mExplodeDelay = atoi(csv.GetNextCell());
                mExplodeOffsetX = atn::atof(csv.GetNextCell());
                mExplodeOffsetY = atn::atof(csv.GetNextCell());
                mExplodeOffsetZ = atn::atof(csv.GetNextCell());
                mExplodeRangeX = atn::atof(csv.GetNextCell());
                mExplodeRangeY = atn::atof(csv.GetNextCell());
                mExplodeRangeZ = atn::atof(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

int Fireworks::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    SetGimmickState(param->mState);
    mExplodeTimer = 1;
    return mState;
}

}  // namespace gmk
