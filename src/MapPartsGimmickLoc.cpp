#include "MapPartsGimmickLoc.h"

#include "AreaEffConfig.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MapManager.h"
#include "MapPartsArea.h"
#include "MemoryTag.h"
#include "Random.h"
#include "TownTask.h"
#include "atn/ChunkFile.h"
#include "atn/Crc.h"
#include "atn/EffectManager.h"
#include "atn/File.h"
#include "atn/LocatorFile.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "boost/function.hpp"

#include <stdlib.h>
#include <string.h>

MapPartsGimmickLoc* MapPartsGimmickLoc::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsGimmickLoc(parent, type, csv);
    }
    return 0;
}

MapPartsGimmickLoc::MapPartsGimmickLoc(atn::Task* parent, int type, atn::CsvTab& csv)
    : MapPartsBase(parent, type), mQueryState(0), mActive(0), mName(""), mVisible(true), mHideBirdView(false),
      mPosition(0.0f, 0.0f, 0.0f), mHideY(0.0f) {
    mFile.LoadRequest(csv.GetNextCell());
    ParseOption(csv);
}

MapPartsGimmickLoc::~MapPartsGimmickLoc() {
    for (unsigned int i = 0; i < mSwings.size(); i++) {
        delete mSwings[i];
    }
}

void MapPartsGimmickLoc::ParseOption(atn::CsvTab& csv) {
    const char* word = csv.GetNextCell();
    do {
        if (strcmp(word, "") != 0) {
            if (strcmp(word, "POSITION") == 0) {
                mPosition.x = atn::atof(csv.GetNextCell());
                mPosition.y = atn::atof(csv.GetNextCell());
                mPosition.z = atn::atof(csv.GetNextCell());
            } else if (strcmp(word, "HIDE_BIRDVIEW") == 0) {
                mHideBirdView = true;
                mHideY = 1e16f;
            } else if (strcmp(word, "HIDE_BIRDVIEW_Y") == 0) {
                mHideBirdView = true;
                mHideY = atn::atof(csv.GetNextCell());
            } else {
                break;
            }
        }
        word = csv.GetNextCell();
    } while (word != 0 && strcmp("", word) != 0);
}

// Loads the texture of a locator file. Without a name it takes the one from the file, which lies in the
// folder "textures" next to it. Inlined in MapPartsGimmickLoc::Query, the name is descriptive.
static inline void LoadTexture(atn::static_string<0x80, char>& name, const atn::LH_Binary& handle,
                               const atn::LocatorFile* file, atn::Texture& texture) {
    if (name == "" && strcmp(file->mTextureName, "") != 0) {
        std::string path = atn::FileGetBranchPath(handle.GetName());
        path += "/textures/";
        path += file->mTextureName;
        name = path.c_str();
    }
    if (!(name == "")) {
        texture.LoadRequest(name.c_str());
    }
}

bool MapPartsGimmickLoc::Query() {
    switch (mQueryState) {
    case 0:
        if (mFile.IsLoading()) {
            return false;
        }
        {
            atn::ChunkFile file;
            file.Fix(mFile.GetBuffer(), mFile.GetSize(), atn::ChunkFile::Callback(), 0);
        }
        if (mFile.GetState() == atn::LoadHandle::STATE_READY) {
            const atn::LocatorFile* file = atn::GetFirstChunk<atn::LocatorFile>(mFile.GetBuffer());
            LoadTexture(mName, mFile, file, mTexture);
        }
        mQueryState = 1;
    case 1:
        if (mTexture.IsLoading()) {
            return false;
        }
        CreateGimmicks();
        mQueryState = 3;
    case 3:
        for (unsigned int i = 0; i < mBeInfos.size(); i++) {
            if (mBeInfos[i].mFile.IsLoading()) {
                return false;
            }
        }
        for (unsigned int i = 0; i < mSwings.size(); i++) {
            if (!mSwings[i]->QuerySwing()) {
                return false;
            }
        }
        if (!IsChildTaskAllQueried()) {
            return false;
        }
        mQueryState = 4;
        break;
    }
    if (mQueryState == 4) {
        if (mActive == 0) {
            mActive = 1;
            for (unsigned int i = 0; i < mBeInfos.size(); i++) {
                int interval = mBeInfos[i].mInterval;
                mBeInfos[i].mWait = interval > 0 ? rand() % interval : 0;
            }
        }
        if (TownTask::instance_ != 0 && TownTask::instance_->IsQueriedTask()) {
            GimmickManager::instance_->Start(this);
        }
        return true;
    }
    return false;
}

// The early return follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
void MapPartsGimmickLoc::Execute() {
    if (!mVisible) {
        return;
    }
    atn::EffectManager* effects = atn::EffectManager::instance_;
    if (mActive == 1) {
        for (unsigned int i = 0; i < mBeInfos.size(); i++) {
            if (mBeInfos[i].mMode == 0) {
                mBeInfos[i].UpdateMatrix();
                effects->SetKind(1);
                if (mBeInfos[i].mName == "be002_014") {
                    effects->SetFadeNear(1);
                }
                atn::eff::nbEffGroup(&mBeInfos[i], 0);
                effects->PlayEx(&mBeInfos[i].mFile, -1, 5, &mBeInfos[i].mMatrix, 0, 0,
                                mBeInfos[i].mScale + GetRandom(-mBeInfos[i].mScaleRange, mBeInfos[i].mScaleRange),
                                &mBeInfos[i].mColor, 0, -1, 1);
                if ((mBeInfos[i].mFlags & BeInfo::FLAG_REFLECT) == BeInfo::FLAG_REFLECT) {
                    effects->GroupSetFlag(&mBeInfos[i], 0, atn::eff::NB_EMIT::FLAG_REFLECT);
                }
                effects->GroupSetFlag(&mBeInfos[i], 0, atn::eff::NB_EMIT::FLAG_THIN_OUT);
                if (mBeInfos[i].mFrames > 0 || mBeInfos[i].mInterval > 0) {
                    int frames = mBeInfos[i].mFrames;
                    if (mBeInfos[i].mInterval > 0) {
                        frames += rand() % (mBeInfos[i].mInterval * 2) - mBeInfos[i].mInterval;
                    }
                    effects->GroupSkip(&mBeInfos[i], 0, frames);
                }
                effects->SetKind(0);
                if (mBeInfos[i].mName == "be002_014") {
                    effects->SetFadeNear(0);
                }
            }
        }
        mActive = 2;
    } else if (mActive == 2) {
        for (unsigned int i = 0; i < mBeInfos.size(); i++) {
            if (mBeInfos[i].mMode == 1) {
                if (mBeInfos[i].mWait <= 0) {
                    mBeInfos[i].UpdateMatrix();
                    effects->SetKind(1);
                    atn::eff::nbEffGroup(&mBeInfos[i], 0);
                    effects->PlayEx(&mBeInfos[i].mFile, -1, 5, &mBeInfos[i].mMatrix, 0, 0,
                                    mBeInfos[i].mScale + GetRandom(-mBeInfos[i].mScaleRange, mBeInfos[i].mScaleRange),
                                    &mBeInfos[i].mColor, 0, -1, 1);
                    effects->SetKind(0);
                    if ((mBeInfos[i].mFlags & BeInfo::FLAG_REFLECT) == BeInfo::FLAG_REFLECT) {
                        effects->GroupSetFlag(&mBeInfos[i], 0, atn::eff::NB_EMIT::FLAG_REFLECT);
                    }
                    effects->GroupSetFlag(&mBeInfos[i], 0, atn::eff::NB_EMIT::FLAG_THIN_OUT);
                    mBeInfos[i].mWait = mBeInfos[i].mFrames;
                    if (mBeInfos[i].mInterval > 0) {
                        mBeInfos[i].mWait += rand() % (mBeInfos[i].mInterval * 2) - mBeInfos[i].mInterval;
                    }
                } else {
                    mBeInfos[i].mWait--;
                }
            }
            mBeInfos[i].UpdateMatrix();
        }
    }
    for (unsigned int i = 0; i < mSwings.size(); i++) {
        mSwings[i]->UpdateSwing();
    }
}

void MapPartsGimmickLoc::Draw() {
    if (mVisible) {
        for (unsigned int i = 0; i < mSwings.size(); i++) {
            mSwings[i]->DrawSwing();
        }
    }
}

void MapPartsGimmickLoc::CreateGimmicks() {
    if (mFile.GetState() == atn::LoadHandle::STATE_READY) {
        // Written out: with atn::GetFirstChunk a call of it would stay here (inlining limit).
        const atn::LocatorFile* file = (const atn::LocatorFile*)(mFile.GetBuffer() + sizeof(atn::ChunkHeader));
        std::string path = atn::FileGetBranchPath(mFile.GetName());
        std::vector<const atn::LocatorNode*> effects;
        std::vector<std::pair<const atn::LocatorNode*, int> > swings;
        for (int i = 0; i < file->mCount; i++) {
            const atn::LocatorNode* locator = file->GetLocator(i);
            const char* name = locator->mName;
            if (strncmp(name, "gm", 2) == 0) {
                int id = atoi(name + 2) * 1000 + atoi(locator->mName + 6);
                int no = atoi(locator->mName + 10);
                int isSwing = 0;
                int flags = 0;
                if (TownTask::GetInstance() != 0 && id / 1000 == 10) {
                    switch (TownTask::GetInstance()->GetMapId()) {
                    case 1:
                    case 3:
                    case 6:
                        switch (id) {
                        case 10017:
                        case 10018:
                        case 10033:
                        case 10034:
                        case 10036:
                        case 10045:
                        case 10046:
                        case 10047:
                            flags = gmk::SwingObjectInstance::FLAG_NO_SWING;
                            isSwing = 1;
                            break;
                        case 10013:
                        case 10019:
                        case 10020:
                        case 10021:
                            flags = 0;
                            isSwing = 1;
                            break;
                        }
                        break;
                    case 2:
                    case 4:
                    case 5:
                        switch (id) {
                        case 10017:
                        case 10018:
                        case 10033:
                        case 10034:
                        case 10036:
                        case 10045:
                        case 10046:
                        case 10047:
                            flags = gmk::SwingObjectInstance::FLAG_NO_SWING | gmk::SwingObjectInstance::FLAG_NO_EFFECT;
                            isSwing = 1;
                            break;
                        case 10013:
                        case 10019:
                        case 10020:
                        case 10021:
                            flags = gmk::SwingObjectInstance::FLAG_NO_EFFECT;
                            isSwing = 1;
                            break;
                        }
                        break;
                    }
                }
                if (isSwing) {
                    swings.push_back(std::make_pair(locator, flags));
                } else {
                    atn::Vector3 rotation(atn::math::DegreeToRadian(locator->mRotation.x),
                                          atn::math::DegreeToRadian(locator->mRotation.y),
                                          atn::math::DegreeToRadian(locator->mRotation.z));
                    const char* text = locator->mParam->mText;
                    atn::Csv csv(text, strlen(text));
                    csv.SetTrimLeft(1);
                    csv.GetNextCell();
                    int state = atoi(csv.GetNextCell());
                    int attribute = atoi(csv.GetNextCell());
                    GimmickCommon* gimmick = GimmickCommon::SetTask(this, id, no);
                    if (gimmick != 0) {
                        gimmick->SetPosition(locator->mPosition + mPosition);
                        gimmick->SetRotation(rotation);
                        gimmick->SetScale(locator->mScale);
                        gimmick->SetLocData(state);
                        gimmick->SetLightMap(&mTexture, locator);
                        gimmick->SetReflect(attribute);
                    }
                }
            } else if (strncmp(name, "be", 2) == 0) {
                effects.push_back(locator);
            }
        }

        if (!swings.empty()) {
            mSwings.Create(swings.size(), MEMORY_TAG_6, "SwingObjectInstances");
            for (unsigned int i = 0; i < swings.size(); i++) {
                const atn::LocatorNode* locator = swings[i].first;
                int id = atoi(locator->mName + 2) * 1000 + atoi(locator->mName + 6);
                int no = atoi(locator->mName + 10);
                atn::Vector3 rotation(atn::math::DegreeToRadian(locator->mRotation.x),
                                      atn::math::DegreeToRadian(locator->mRotation.y),
                                      atn::math::DegreeToRadian(locator->mRotation.z));
                const char* text = locator->mParam->mText;
                atn::Csv csv(text, strlen(text));
                csv.SetTrimLeft(1);
                csv.GetNextCell();
                if ((atoi(csv.GetNextCell()) & 2) == 2) {
                    swings[i].second |= 2;
                }
                mSwings[i] =
                    new (MEMORY_TAG_6, "", "", 0) gmk::SwingObjectInstance(id, no, locator, swings[i].second);
                atn::Matrix3x4 matrix = atn::ScaleMatrix(locator->mScale);
                matrix.PreMultiply(atn::EulerMatrix(rotation));
                matrix.PreMultiply(atn::TransMatrix(locator->mPosition + mPosition));
                mSwings[i]->GetInstance()->SetMatrix(matrix);
                mSwings[i]->SetLightMap(&mTexture);
                const atn::LocatorInstance* param = locator->mParam;
                mSwings[i]->GetInstance()->SetLightMapRect(param->mLightMapOffset, param->mLightMapScale);
            }
        }

        mBeInfos.Create(effects.size(), MEMORY_TAG_7, "BeInfoList");
        std::string directory("/map/be/");
        for (unsigned int i = 0; i < effects.size(); i++) {
            const atn::LocatorNode* locator = effects[i];
            const char* text = locator->mParam->mText;
            atn::Csv csv(text, strlen(text));
            csv.SetTrimLeft(1);
            atn::Vector3 rotation(atn::math::DegreeToRadian(locator->mRotation.x),
                                  atn::math::DegreeToRadian(locator->mRotation.y),
                                  atn::math::DegreeToRadian(locator->mRotation.z));
            mBeInfos[i].mName = csv.GetNextCell();
            mBeInfos[i].mFile.LoadRequest((directory + mBeInfos[i].mName.c_str() + ".eff").c_str());
            mBeInfos[i].mPosition = locator->mPosition + mPosition;
            mBeInfos[i].mRotation = rotation;
            mBeInfos[i].mScale = locator->mScale.x;
            mBeInfos[i].UpdateMatrix();
            mBeInfos[i].mColor.Set(1.0f, 1.0f, 1.0f, 1.0f);
            mBeInfos[i].mMode = atoi(csv.GetNextCell());
            mBeInfos[i].mFrames = atoi(csv.GetNextCell());
            mBeInfos[i].mInterval = atoi(csv.GetNextCell());
            mBeInfos[i].mScaleRange = atn::atof(csv.GetNextCell());
            mBeInfos[i].mFlags = atoi(csv.GetNextCell());
            mBeInfos[i].mWait = mBeInfos[i].mInterval > 0 ? rand() % mBeInfos[i].mInterval : 0;
        }
    }
}

void MapPartsGimmickLoc::SetAreaEffConfig() {
    if (MapManager::instance_ != 0) {
        for (unsigned int i = 0; i < mBeInfos.size(); i++) {
            atn::Sphere sphere(mBeInfos[i].mPosition, 5.0f);
            MapArea* area = MapManager::instance_->FindArea(sphere);
            if (area != 0 && area->mEffConfig != 0) {
                mBeInfos[i].mColor = *area->mEffConfig->GetColor(0, mBeInfos[i].mName.c_str());
                if (mActive == 2) {
                    atn::EffectManager::instance_->GroupSetColor(&mBeInfos[i], 0, &mBeInfos[i].mColor);
                }
            }
        }
    }
}

void MapPartsGimmickLoc::MoveEffects(const atn::Vector3& offset, const atn::Vector3& rotation) {
    for (unsigned int i = 0; i < mBeInfos.size(); i++) {
        mBeInfos[i].mPosition += offset;
        mBeInfos[i].mPosition.Transform(atn::EulerMatrix(rotation));
        mBeInfos[i].mRotation += rotation;
    }
}

void MapPartsGimmickLoc::Start() {
    if (mActive == 0) {
        mActive = 1;
        for (unsigned int i = 0; i < mBeInfos.size(); i++) {
            mBeInfos[i].mWait = mBeInfos[i].mInterval > 0 ? rand() % mBeInfos[i].mInterval : 0;
        }
    }
}

void MapPartsGimmickLoc::Stop() {
    mActive = 0;
    atn::EffectManager* effects = atn::EffectManager::instance_;
    for (unsigned int i = 0; i < mBeInfos.size(); i++) {
        effects->GroupClear(&mBeInfos[i], 0, 0);
    }
}

void MapPartsGimmickLoc::SetScene(atn::Scene* scene) {
    for (GimmickCommon* gimmick = static_cast<GimmickCommon*>(mFirstChild); gimmick != 0;
         gimmick = static_cast<GimmickCommon*>(gimmick->GetNextSibling())) {
        gimmick->SetScene(scene);
    }
    for (unsigned int i = 0; i < mSwings.size(); i++) {
        mSwings[i]->SetScene(scene);
    }
}

void MapPartsGimmickLoc::SetAreaScenes(MapPartsArea* areas) {
    for (unsigned int i = 0; i < mSwings.size(); i++) {
        atn::Sphere sphere = mSwings[i]->GetInstance()->mSphere;
        MapArea* area = areas->FindArea(sphere);
        if (area != 0) {
            mSwings[i]->SetScene(&area->mScene);
        } else {
            mSwings[i]->SetScene(atn::RenderManager::instance_->GetMainScene());
        }
    }
}

void MapPartsGimmickLoc::SetVisibleByName(unsigned int nameCrc, int visible) {
    std::string name = atn::FileGetLeaf(mFile.GetName());
    if (nameCrc == atn::crc32(name.c_str()) || nameCrc == atn::crc32("<all>")) {
        mVisible = visible != 0;
        if (mVisible) {
            Start();
            MeltChildTasks();
        } else {
            Stop();
            FreezeChildTasks();
        }
    }
}

bool MapPartsGimmickLoc::IsHideBirdView(const atn::Vector3& pos) {
    return mHideBirdView && mHideY > 10.0f + pos.y;
}
