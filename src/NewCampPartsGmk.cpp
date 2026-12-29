#include "NewCampPartsGmk.h"

#include <string.h>

#include "MapPartsLocatorSet.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "NewCampTask.h"
#include "atn/Color.h"
#include "atn/Crc.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"

static const char* const sLocatorSetName = "menu_back";

// Building of the map for one part, sizeof 0x24, 0x8075B32C. The name is descriptive.
struct PartBuilding {
    char mName[0x20];  // +0x00
    int mUnk20;        // +0x20, never used
};

static const PartBuilding sPartBuildings[NewCampPartsGmk::PART_NUM] = {
    {"menu_back30_0000", 0},
    {"menu_back30_0007", 0},
    {"menu_back30_0004", 0},
    {"menu_back30_0009", 0},
    {"menu_back30_0001", 0},
    {"menu_back30_0002", 0},
    {"menu_back30_0008", 0},
    {"menu_back30_0006", 0},
    {"", 0},
    {"", 0},
    {"menu_back20_0001", 1},
    {"menu_back21_0001", 1},
    {"", 0},
};

// 0x807C8FF0, name descriptive: clear color by the background. The first one is never read, because StartBack
// takes the color of the map for background 0.
static const atn::Color sClearColors[8] = {
    atn::Color(1.0f, 1.0f, 1.0f, 1.0f),
    atn::Color(0.05f, 0.05f, 0.05f, 1.0f),
    atn::Color(1.0f, 171.0f / 255.0f, 97.0f / 255.0f, 1.0f),
    atn::Color(0.0f, 0.0f, 32.0f / 255.0f, 1.0f),
    atn::Color(219.0f / 255.0f, 214.0f / 255.0f, 92.0f / 255.0f, 1.0f),
    atn::Color(74.0f / 255.0f, 35.0f / 255.0f, 95.0f / 255.0f, 1.0f),
    atn::Color(209.0f / 255.0f, 153.0f / 255.0f, 170.0f / 255.0f, 1.0f),
    atn::Color(179.0f / 255.0f, 209.0f / 255.0f, 172.0f / 255.0f, 1.0f),
};

// 0x807C9070, name descriptive: the same for the switched-off camp variation. Only the first color
// differs, dark instead of white, as camp_font_conf.csv has bright colors for the dark texts.
static const atn::Color sVariationClearColors[8] = {
    atn::Color(0.0f, 0.0f, 0.3137f, 1.0f),
    atn::Color(0.05f, 0.05f, 0.05f, 1.0f),
    atn::Color(1.0f, 171.0f / 255.0f, 97.0f / 255.0f, 1.0f),
    atn::Color(0.0f, 0.0f, 32.0f / 255.0f, 1.0f),
    atn::Color(219.0f / 255.0f, 214.0f / 255.0f, 92.0f / 255.0f, 1.0f),
    atn::Color(74.0f / 255.0f, 35.0f / 255.0f, 95.0f / 255.0f, 1.0f),
    atn::Color(209.0f / 255.0f, 153.0f / 255.0f, 170.0f / 255.0f, 1.0f),
    atn::Color(179.0f / 255.0f, 209.0f / 255.0f, 172.0f / 255.0f, 1.0f),
};

NewCampPartsGmk* NewCampPartsGmk::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsGmk(parent);
    }
    return 0;
}

NewCampPartsGmk::NewCampPartsGmk(NewCampTask* parent) : NewCampPartsBase(parent) {
    mFolderName = "menu_back";
    mPartNum = PART_NUM;
    if (mPartNum > 0) {
        mBackParts.reset(new (MEMORY_TAG_1, "", "", 0) GmkPart[mPartNum]);
    }
    mEfps[0].LoadRequest("/effect/be010_007.efp");
}

NewCampPartsGmk::~NewCampPartsGmk() {}

int NewCampPartsGmk::IsLoading() {
    return mEfps[0].IsLoading() != 0;
}

void NewCampPartsGmk::SetMap(MapTask* map) {
    for (MapPartsBase* mapParts = map->mParts; mapParts != 0; mapParts = mapParts->GetNext()) {
        if (mapParts->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
            MapPartsLocatorSet* set = static_cast<MapPartsLocatorSet*>(mapParts);
            const char* name = set->GetName();
            for (int i = 0; i < mPartNum; i++) {
                if (strstr(name, sLocatorSetName) != 0) {
                    for (int j = 0; j < set->GetBuildingNum(); j++) {
                        MapLocatorInstance* building = set->GetBuilding(j);
                        if (building->GetNameCrc() == atn::crc32(sPartBuildings[i].mName)) {
                            mBackParts[i].mLocator = building;
                            mBackParts[i].mBaseMatrix = mBackParts[i].GetInstance()->mMtx;
                        }
                    }
                }
            }
        }
    }
}

void NewCampPartsGmk::Execute() {}

void NewCampPartsGmk::Draw() {}

void NewCampPartsGmk::Open() {}

void NewCampPartsGmk::Close() {
    atn::EffectManager::instance_->GroupClear(this, 1, 0);
}

void NewCampPartsGmk::StartPageEffects(int pageNo) {
    atn::EffectManager::instance_->GroupClear(this, 1, 0);
    atn::EffectManager::GetInstance()->mDirector.mDrawGroup = 1;
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CAMP);
    atn::eff::nbEffGroup(this, 1);
    GmkPart* part = &mBackParts[pageNo];
    if (part->FindModel() != 0) {
        atn::Matrix3x4 rot = atn::GetRotationMatrix(part->mBaseMatrix);
        atn::Vector3 dir(0.0f, 0.0f, 1.0f);
        dir.Transform(rot);
        atn::DirectionToRotation(dir);
        atn::EffectManager::instance_->PlayEfp(mEfps[0], mBackParts[pageNo].mBaseMatrix.GetTranslation(), dir, 1.0f);
    }
    atn::EffectManager::instance_->GroupSkip(this, 1, 30);
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    atn::EffectManager::instance_->mDirector.mDrawGroup = 0;
}

// NewCampTask::RefreshPages calls this after a change of the camp variation. The one that was switched off probably took
// the colors of sVariationClearColors here, which nothing reads now; how is unknown.
void NewCampPartsGmk::StartBack(int backType, int pageNo) {
    if (backType == 0) {
        GmkPart* parts = mBackParts.get();
        if (parts[11].mLocator != 0) {
            parts[11].mLocator->mFlag.mIsHidden = 0;
        }
        if (parts[12].mLocator != 0) {
            parts[12].mLocator->mFlag.mIsHidden = 0;
        }
        atn::RenderConfig::instance_->SetClearColor(mCampTask->GetMenuBackup().mClearColor);
    } else {
        GmkPart* parts = mBackParts.get();
        if (parts[11].mLocator != 0) {
            parts[11].mLocator->mFlag.mIsHidden = 1;
        }
        if (parts[12].mLocator != 0) {
            parts[12].mLocator->mFlag.mIsHidden = 1;
        }
        atn::RenderConfig::instance_->SetClearColor(sClearColors[backType]);
    }
    if (mCampTask->mBackType == 0 || mCampTask->mBackType == 1) {
        StartPageEffects(pageNo);
    } else {
        atn::EffectManager::instance_->GroupClear(this, 1, 0);
    }
}
