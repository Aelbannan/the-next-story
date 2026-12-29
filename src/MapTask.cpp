#include "MapTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GimmickManager.h"
#include "MapManager.h"
#include "MapPartsFactory.h"
#include "MapPartsGimmickLoc.h"
#include "MapPartsModel.h"
#include "MapPartsRain.h"
#include "MemoryTag.h"
#include "TownTask.h"
#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/GraphicsDevice.h"
#include "atn/LayerReflect.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "macros.h"

#include <revolution/GX.h>
#include <stdio.h>
#include <string.h>

void MapTask::OnChangeEnable(void* listener, void* value) {
    MapTask* map = (MapTask*)listener;
    map->SetPartsVisible("<all>", **(int**)value);
}

int MapTask::IsNoDepthMap(int type, int id, int subId) {
    if (type == MAP_TYPE_TOWN) {
        return 1;
    }
    if (type == MAP_TYPE_DUNGEON) {
        if (id == db::DUNGEON_LIZARD_CAVE) {
            return subId == 1 || subId == 3;
        }
        if (id == db::DUNGEON_CASTLE_BALL) {
            return subId == 1 || subId == 3;
        }
        if (id == db::DUNGEON_GURG_SHIP && subId == 1) {
            return 1;
        }
        if (id == db::DUNGEON_GURG_SHIP_2 && subId == 2) {
            return 1;
        }
        if (id == db::DUNGEON_MANSION && subId == 1) {
            return 1;
        }
        if (id == db::DUNGEON_MYSTIC_FOREST && subId == 1) {
            return 1;
        }
        if (id == db::DUNGEON_GURG_BASE) {
            return 1;
        }
        if (id == db::DUNGEON_UNDERGROUND_PASSAGE) {
            return 1;
        }
        if (id == db::DUNGEON_CASTLE_4) {
            return subId == 2 || subId == 3;
        }
        if (id == db::DUNGEON_CANNON_BASE) {
            return subId == 1 || subId == 2;
        }
        if (id == db::DUNGEON_CASTLE_BOMBARDMENT && subId == 3) {
            return 1;
        }
        if (id == db::DUNGEON_FORTRESS_ISLAND) {
            return 1;
        }
        if (id == db::DUNGEON_LIZARD_CAVE_4 && subId == 3) {
            return 1;
        }
        if (id == db::DUNGEON_BANDIT_STOREHOUSE && subId == 1) {
            return 1;
        }
        if (id == db::DUNGEON_CASTLE_2) {
            return subId == 2 || subId == 3 || subId == 6;
        }
        if (id == db::DUNGEON_CASTLE_POST_WAR) {
            return subId == 2 || subId == 3 || subId == 6 || subId == 8;
        }
        if (id == db::DUNGEON_LIZARD_CAVE_5) {
            return 1;
        }
        if (id == db::DUNGEON_LAST) {
            return subId == 5 || subId == 8;
        }
        if (id == db::DUNGEON_STAR_TOWER_3) {
            return subId == 1;
        }
    }
    if (type == MAP_TYPE_MP_COOP || type == MAP_TYPE_MP_PVP) {
        return 1;
    }
    return 0;
}

int MapTask::GetMapNameFromId(char* name, int type, int id, int subId) {
    switch (type) {
        case MAP_TYPE_WORLD:
            sprintf(name, "wd%03d_%02d\0", id, subId);
            break;
        case MAP_TYPE_TOWN:
            sprintf(name, "tw%02d_%02d\0", id, subId);
            break;
        case MAP_TYPE_DUNGEON:
            sprintf(name, "dg%03d_%02d\0", id, subId);
            break;
        case MAP_TYPE_MP_COOP:
        case MAP_TYPE_MP_PVP:
            sprintf(name, "mp%03d_%02d\0", id, subId);
            break;
        default:
            return 0;
    }
    return 1;
}

int MapTask::GetMapGroupName(char* name, int type, int id, int subId) {
    switch (type) {
        case MAP_TYPE_WORLD:
            sprintf(name, "wd%03d\0", id);
            break;
        case MAP_TYPE_TOWN:
            sprintf(name, "tw%02d\0", id);
            break;
        case MAP_TYPE_DUNGEON:
            sprintf(name, "dg%03d\0", id);
            break;
        case MAP_TYPE_MP_COOP:
        case MAP_TYPE_MP_PVP:
            sprintf(name, "mp%03d\0", id);
            break;
        default:
            return 0;
    }
    return 1;
}

MapTask* MapTask::SetTask(atn::Task* parent, const char* fileName) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapTask(parent, fileName);
    }
    return 0;
}

MapTask* MapTask::SetTask(atn::Task* parent, int type, int id, int subId) {
    if (parent != 0) {
        if (type == MAP_TYPE_TOWN) {
            return new (MEMORY_TAG_12, "", "", 0) TownTask(parent, type, id, subId);
        }
        return new (MEMORY_TAG_12, "", "", 0) MapTask(parent, type, id, subId);
    }
    return 0;
}

MapTask::MapTask(atn::Task* parent, const char* fileName)
    : atn::Task(parent), mType(MAP_TYPE_WORLD), mId(0), mSubId(0), mMapIdTable(0), mParts(0), mIsLoaded(0),
      mClearColor(0.0f, 0.0f, 0.0f, 1.0f), mBlendArea(0), mFolder(0), mCameraId(0), mCameraFadeFrame(0),
      mDefaultCameraId(0), mHasCeiling(0), mNearEnd(0.0f), mIsRenderLocked(0), mIsTown(0), mUnk100(0),
      mBrightness(0), mAreaIndex(0), mLastAreaIndex(0), mAreaBlend(0.0f), mAreaBlendSpeed(0.01f), mEnabled(1) {
    mBox.mMin = atn::Vector3(1e16f, 1e16f, 1e16f);
    mBox.mMax = atn::Vector3(-1e16f, -1e16f, -1e16f);
    if (MapManager::instance_ != 0) {
        MapManager::instance_->AddMap(this);
    }
    mMapFile.LoadRequest(fileName);
}

// The name is descriptive.
static int GetMapFileName(char* fileName, int type, int id, int subId) {
    char name[256];
    if (MapTask::GetMapNameFromId(name, type, id, subId)) {
        if (type == MapTask::MAP_TYPE_TOWN) {
            sprintf(fileName, "/database/map/%s.twn", name);
        } else {
            sprintf(fileName, "/database/map/%s.map", name);
        }
        return 1;
    }
    return 0;
}

MapTask::MapTask(atn::Task* parent, int type, int id, int subId)
    : atn::Task(parent), mType(type), mId(id), mSubId(subId), mMapIdTable(0), mParts(0), mIsLoaded(0),
      mClearColor(0.0f, 0.0f, 0.0f, 1.0f), mBlendArea(0), mFolder(0), mCameraId(0), mCameraFadeFrame(0),
      mDefaultCameraId(0), mHasCeiling(0), mNearEnd(0.0f), mIsRenderLocked(0), mIsTown(0), mUnk100(0),
      mBrightness(0), mAreaIndex(0), mLastAreaIndex(0), mAreaBlend(0.0f), mAreaBlendSpeed(0.01f), mEnabled(1) {
    mBox.mMin = atn::Vector3(1e16f, 1e16f, 1e16f);
    mBox.mMax = atn::Vector3(-1e16f, -1e16f, -1e16f);
    if (MapManager::instance_ != 0) {
        MapManager::instance_->AddMap(this);
    }
    char fileName[256];
    if (GetMapFileName(fileName, type, id, subId)) {
        mMapFile.LoadRequest(fileName);
    }
    mMapIdTable = db::GetMapIdTableFromId(type, id, subId);
    if (mMapIdTable != 0) {
        char path[256];
        if (mMapIdTable->mCameraFile[0] != '\0') {
            sprintf(path, "/database/camera/%s.csv", mMapIdTable->mCameraFile);
            mCameraFile.LoadRequest(path);
        }
        if (mMapIdTable->mAmbientCameraFile[0] != '\0') {
            sprintf(path, "/camera/ambient/%s.xsca", mMapIdTable->mAmbientCameraFile);
            mAmbientCamera.LoadRequest(path);
        }
        int width = atn::GraphicsDevice::instance_->GetWidth() / 2;
        int height = atn::GraphicsDevice::instance_->GetHeight() / 2;
        if (mMapIdTable->mReflectScale > 0) {
            width *= mMapIdTable->mReflectScale;
            height *= mMapIdTable->mReflectScale;
        }
        if (type == MAP_TYPE_TOWN) {
            width = atn::GraphicsDevice::instance_->GetWidth() / 4;
            height = atn::GraphicsDevice::instance_->GetHeight() / 4;
        }
        atn::Texture& texture =
            static_cast<atn::LayerReflect*>(
                atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT))->GetTexture();
        int oldWidth = texture.GetWidth();
        int oldHeight = texture.GetHeight();
        if (oldWidth != width || oldHeight != height) {
            texture.Create(width, height, GX_TF_RGB565, 0, "ReflectionTexture");
            GXInitTexObjLOD(texture.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE,
                            GX_ANISO_1);
        }
    }
    if (GimmickManager::instance_ != 0) {
        GimmickManager::instance_->LoadSeTable(mType, mId, mSubId);
    }
    if (id == db::DUNGEON_STAR_TOWER_1 || id == db::DUNGEON_STAR_TOWER_3) {
        mBrightness = 1;
    }
}

MapTask::~MapTask() {
    mIsLoaded = 0xDEADBEEF;
    if (MapManager::instance_ != 0) {
        MapManager::instance_->RemoveMap(this);
    }
    atn::RenderManager::instance_->SetScene(0);
    atn::ModelInstanceEntry::UpdateInstances();
    mCameraFile.Release();
}

bool MapTask::Query() {
    if (mIsLoaded == 0) {
        if (mMapFile.IsLoading()) {
            return false;
        }
        mFolder = mMindows.CreateFolder(atn::FileGetLeaf(mMapFile.GetName()).c_str());
        mFolder->AddInt("Brightness", &mBrightness, 0, 3, 1, 0, 0);
        mFolder->AddBool("Enable", &mEnabled, OnChangeEnable, this);
        atn::MindowsFolder* folder = mFolder->AddFolder("AreaChange");
        folder->AddInt("Index", &mAreaIndex, 0, 8, 1, 0, 0);
        folder->AddFloat("Blend", &mAreaBlend, 0.0f, 1.0f, 0.01f, 0, 0);
        folder->AddFloat("BlendSpeed", &mAreaBlendSpeed, 0.0f, 1.0f, 0.01f, 0, 0);
        ReadMapFile();
        mIsLoaded = 1;
        if (IsRenderLocked() == 0) {
            atn::RenderConfig::instance_->SetClearColor(mClearColor);
        }
        mMapFile.Release();
    }
    if (IsChildTaskAllQueried() && !mCameraFile.IsLoading() && !mAmbientCamera.IsLoading()) {
        if (GameTask::instance_ != 0 && (TownTask::instance_ == 0 || TownTask::instance_ == this) &&
            mType != MAP_TYPE_5 &&
            mType != MAP_TYPE_6) {
            GameTask::instance_->GetCamera().InitParams();
            SetCameraId(0, 0, -1, 0);
            float rate = mMapIdTable != 0 ? mMapIdTable->mAmbientCameraRate : 1.0f;
            atn::XSCAObject* xsca = mAmbientCamera.GetXsca();
            GameCamera& camera = GameTask::instance_->GetCamera();
            camera.mAmbientCamera = xsca;
            camera.mAmbientRate = rate;
        }
        for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
            part->SetTaskPause(0);
        }
        for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
            mBox = mBox.GetUnion(part->MakeBox(0));
            part->SetMindows(mFolder);
            if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                static_cast<MapPartsGimmickLoc*>(part)->SetAreaEffConfig();
            }
            if (part->HasCeiling()) {
                mHasCeiling = 1;
            }
        }
        SetPartsScenes();
        mNearEnd = atn::RenderConfig::instance_->GetDof().mNearEnd;

        // All rains of the areas that are mixed need the same number of drops.
        int count = 0;
        for (unsigned int i = 0; i < mAreas.size(); i++) {
            const std::vector<MapArea*>& areas = mAreas[i]->GetAreas();
            for (unsigned int j = 0; j < areas.size(); j++) {
                MapArea* area = areas[j];
                if (area->mRain != 0) {
                    if (area->mRain->mEnabled != 0) {
                        count = MAX(count, area->mRain->mRain.mCount);
                    } else {
                        area->mRain->mRain.SetCount(0);
                    }
                    area->mRain->SetTaskPause(0);
                    if (mBlendArea != 0) {
                        area->mRain->FreezeTask();
                    }
                }
            }
        }
        if (mBlendArea != 0 && count > 0) {
            for (unsigned int i = 0; i < mBlendArea->mAreas.size(); i++) {
                MapArea* area = mBlendArea->mAreas[i];
                if (area->mRain != 0) {
                    area->mRain->mEnabled = 1;
                    area->mRain->mRain.SetCount(count);
                    area->mRain->CreateDrops();
                    area->mRain->SetTaskPause(0);
                }
            }
            UpdateArea();
        }
        return true;
    }
    return false;
}

void MapTask::SetPartsScenes() {
    MapPartsArea* areas = GetCurrentArea();
    if (areas == 0) {
        return;
    }
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (part->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
            static_cast<MapPartsLocatorSet*>(part)->SetAreaScenes(areas);
        } else if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
            static_cast<MapPartsGimmickLoc*>(part)->SetAreaScenes(areas);
        }
    }
    int count = areas->mAreas.size();
    for (int i = 0; i < count; i++) {
        MapArea* area = areas->mAreas[i];
        for (unsigned int j = 0; j < areas->mAreas[i]->mNames.size(); j++) {
            const std::string& areaName = area->mNames[j];
            for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
                if (part->GetType() == MapPartsBase::TYPE_MODEL) {
                    MapPartsModel* model = static_cast<MapPartsModel*>(part);
                    std::string name =
                        atn::FileGetNameWithoutExtension(atn::FileGetLeaf(model->GetModel().GetName()));
                    if (areaName == name) {
                        model->GetModel().SetScene(&area->mScene);
                    }
                } else if (part->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
                    MapPartsLocatorSet* locators = static_cast<MapPartsLocatorSet*>(part);
                    std::string name = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(locators->GetName()));
                    if (areaName == name) {
                        locators->SetScene(&area->mScene);
                    }
                } else if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
                    MapPartsGimmickLoc* gimmicks = static_cast<MapPartsGimmickLoc*>(part);
                    std::string name = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(gimmicks->GetFileName()));
                    if (areaName == name) {
                        gimmicks->SetScene(&area->mScene);
                    }
                }
            }
        }
    }
}

void MapTask::Execute() {
    UpdateArea();
    MapPartsArea* areas = GetCurrentArea();
    if (areas != 0) {
        for (unsigned int i = 0; i < areas->mAreas.size(); i++) {
            MapArea* area = areas->mAreas[i];
            for (unsigned int j = 0; j < area->mMatColors.size(); j++) {
                MapPartsModel* model = static_cast<MapPartsModel*>(FindParts(0, area->mMatColors[j].mNameCrc));
                if (model != 0) {
                    model->GetModel().SetColor(area->mMatColors[j].mColor);
                }
            }
        }
    }
    if (IsRenderLocked() == 0) {
        atn::ModelInstanceEntry::UpdateInstances();
    }
    if (TownTask::instance_ == 0 && atn::RenderManager::instance_->GetScene()->mCloudMapOverride == 0) {
        if (atn::RenderManager::instance_->GetMainScene()->GetCloudMap() != 0) {
            atn::RenderManager::instance_->GetMainScene()->GetCloudMap()->Update();
        }
    }
}

void MapTask::Draw() {
    if (Config::instance_->mDrawMapBounds != 0) {
        mBox.DrawEdges(0xFF00FFFF);
    }
}

// 0 for the towns and dungeon 18-1. The name is descriptive.
static int GetMapDeferred(int type, int id, int subId) {
    if (type == MapTask::MAP_TYPE_TOWN) {
        return 0;
    }
    if (type == MapTask::MAP_TYPE_DUNGEON) {
        if (id == db::DUNGEON_LIZARD_CAVE && subId == 3) {
            return 1;
        }
        if (id == db::DUNGEON_MYSTIC_FOREST && subId == 1) {
            return 0;
        }
        return 1;
    }
    return 1;
}

void MapTask::ReadMapFile() {
    atn::CsvTab csv(mMapFile.GetBuffer(), mMapFile.GetSize());
    if (IsRenderLocked() == 0) {
        atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
        atn::RenderManager::instance_->GetMainScene()->SetCloudTexture(0);
        atn::RenderConfig::instance_->ResetEffects();
        atn::RenderConfig::instance_->GetGamma().mEnabled = 0;
        atn::RenderConfig::instance_->ResetShadow();
        atn::RenderConfig::instance_->SetClearColor(atn::Color(0.0f, 0.0f, 0.0f, 1.0f));
        atn::RenderConfig::instance_->mNoDepth = IsNoDepthMap(mType, mId, mSubId);
        atn::RenderConfig::instance_->mDeferred = GetMapDeferred(mType, mId, mSubId);
        atn::PostFxManager::instance_->mGodRay.mColor.Set(0.0f, 0.0f, 0.0f, 0.0f);
        for (int i = 0; i < atn::RenderManager::LAYER_NUM; i++) {
            if (atn::RenderManager::instance_->GetLayer(i) != 0) {
                atn::RenderManager::instance_->GetLayer(i)->SetEnabled(1);
            }
        }
    }
    CreateParts(csv, 0);
}

void MapTask::AddParts(MapPartsBase* part) {
    if (part != 0) {
        part->SetTaskPause(1);
        if (mParts == 0) {
            mParts = part;
        } else {
            mParts->LinkTail(part);
        }
    }
}

void MapTask::DeleteParts(MapPartsBase* part) {
    if (part == 0) {
        return;
    }
    if (part == mParts) {
        mParts = part->GetNext();  // BUG: the task is not deleted, as it is below
        return;
    }
    for (MapPartsBase* p = mParts; p != 0; p = p->GetNext()) {
        if (p->GetNext() == part) {
            p->SetNext(part->GetNext());
            part->SetNext(0);
            part->DeleteTask();
            return;
        }
    }
}

void MapTask::CreateParts(atn::CsvTab& csv, int update) {
    int isLocked = mIsRenderLocked;
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == '\0' || cell[0] == '#') {
            continue;
        }
        if (strcmp(cell, "AMBIENT_COLOR") == 0 && isLocked == 0) {
            atn::Scene* scene = atn::RenderManager::instance_->GetScene();
            scene->GetAmbientLight().r = atn::atof(csv.GetNextCell());
            scene->GetAmbientLight().g = atn::atof(csv.GetNextCell());
            scene->GetAmbientLight().b = atn::atof(csv.GetNextCell());
            scene->GetAmbientLight().a = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "CLEAR_COLOR") == 0 && isLocked == 0) {
            mClearColor.r = atn::atof(csv.GetNextCell());
            mClearColor.g = atn::atof(csv.GetNextCell());
            mClearColor.b = atn::atof(csv.GetNextCell());
            atn::RenderConfig::instance_->SetClearColor(mClearColor);
        } else if (strcmp(cell, "CLOUDMAP") == 0 && isLocked == 0) {
            atn::Scene* scene = atn::RenderManager::instance_->GetScene();
            atn::CoverageMap unused;  // not used in the game either
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            scene->SetCloudTexture(csv.GetNextCell());
            scene->GetCloudMap()->mCenter = atn::Vector2(0.0f, 0.0f);
            scene->GetCloudMap()->mSize = atn::Vector2(x, y);
        } else if (strcmp(cell, "CAMERA_CLIP") == 0 && isLocked == 0) {
            float nearClip = atn::atof(csv.GetNextCell());
            float farClip = atn::atof(csv.GetNextCell());
            atn::RenderConfig::instance_->SetCameraFarClip(farClip);
            atn::RenderConfig::instance_->SetCameraNearClip(nearClip);
        } else if (strcmp(cell, "DOF") == 0 && isLocked == 0) {
            int enabled = strcmp(csv.GetNextCell(), "true") == 0;
            atn::RenderConfig::instance_->mDof.mEnabled = enabled;
            if (enabled) {
                atn::RenderConfig::Dof dof;
                dof.mEnabled = enabled;
                dof.mStart = atn::atof(csv.GetNextCell());
                dof.mEnd = atn::atof(csv.GetNextCell());
                dof.mNearStart = atn::atof(csv.GetNextCell());
                dof.mNearEnd = atn::atof(csv.GetNextCell());
                const char* option = csv.GetNextCell();
                if (strcmp("", option) != 0) {
                    dof.mBlurWidth = atn::atof(option);
                    dof.mBlurHeight = atn::atof(csv.GetNextCell());
                }
                option = csv.GetNextCell();
                if (strcmp("", option) != 0) {
                    dof.mClearFar = strcmp(option, "CLEARFAR") == 0;
                }
                atn::RenderConfig::instance_->SetDof(dof);
            }
        } else if (strcmp(cell, "FOG") == 0 && isLocked == 0) {
            atn::Scene* scene = atn::RenderManager::instance_->GetScene();
            int enabled = strcmp(csv.GetNextCell(), "ON") == 0;
            if (enabled) {
                int mode = atn::atoi(csv.GetNextCell());
                float start = atn::atof(csv.GetNextCell());
                float end = atn::atof(csv.GetNextCell());
                float r = atn::atof(csv.GetNextCell());
                float g = atn::atof(csv.GetNextCell());
                float b = atn::atof(csv.GetNextCell());
                scene->GetFog().mMode = mode;
                scene->GetFog().mStart = start;
                scene->GetFog().mEnd = end;
                scene->GetFog().mColor = atn::Color(r, g, b, 1.0f);
            } else {
                scene->GetFog().mMode = atn::FogSettings::MODE_NONE;
            }
        } else if (strcmp(cell, "BLOOM") == 0 && isLocked == 0) {
            int enabled = strcmp(csv.GetNextCell(), "true") == 0;
            atn::RenderConfig::instance_->mBloom.mEnabled = enabled;
            if (enabled) {
                atn::RenderConfig::Bloom bloom = atn::RenderConfig::instance_->GetBloom();
                for (int i = 0; i < 3; i++) {
                    if (strcmp("", csv.GetNextCell()) == 0) {
                        break;
                    }
                    bloom.mColor[i].r = atn::atof(csv.GetCurrentCell());
                    bloom.mColor[i].g = atn::atof(csv.GetNextCell());
                    bloom.mColor[i].b = atn::atof(csv.GetNextCell());
                    bloom.mBias[i] = atn::atoi(csv.GetNextCell());
                    bloom.mScale[i] = atn::atoi(csv.GetNextCell());
                }
                const char* option = csv.GetNextCell();
                if (strcmp("", option) != 0) {
                    bloom.mBlurWidth = atn::atof(option);
                    bloom.mBlurHeight = atn::atof(csv.GetNextCell());
                    bloom.mBlurAngle = atn::atof(csv.GetNextCell());
                }
                atn::RenderConfig::instance_->SetBloom(bloom);
            }
        } else if (strcmp(cell, "GODRAY") == 0 && isLocked == 0) {
            atn::RenderConfig::GodRay godRay;
            godRay.ReadCsv(csv);
            atn::RenderConfig::instance_->SetGodRay(godRay);
        } else if (strcmp(cell, "SHADOW") == 0 && isLocked == 0) {
            atn::RenderConfig::instance_->GetShadowParams().ReadCsv(csv);
        } else if (strcmp(cell, "GAMMA") == 0 && isLocked == 0) {
            atn::RenderConfig::instance_->GetGamma().ReadCsv(csv);
        } else if (strcmp(cell, "REFLECT") == 0 && isLocked == 0) {
            atn::Scene* scene = atn::RenderManager::instance_->GetScene();
            scene->SetReflect(1);
            atn::Plane2 plane;
            plane.mNormal =
                atn::Vector3(atn::atof(csv.GetNextCell()), atn::atof(csv.GetNextCell()), atn::atof(csv.GetNextCell()));
            plane.mDistance = atn::atof(csv.GetNextCell());
            if (strcmp(csv.GetNextCell(), "OFF") == 0) {
                scene->SetReflect(0);
            }
            scene->SetReflectPlane(plane);
        } else if (strcmp(cell, "LIGHT") == 0 && isLocked == 0) {
            if (strcmp(csv.GetNextCell(), "KEY") == 0) {
                float r = atn::atof(csv.GetNextCell());
                float g = atn::atof(csv.GetNextCell());
                float b = atn::atof(csv.GetNextCell());
                float a = atn::atof(csv.GetNextCell());
                float x = atn::atof(csv.GetNextCell());
                float y = atn::atof(csv.GetNextCell());
                float z = atn::atof(csv.GetNextCell());
                atn::Scene* scene = atn::RenderManager::instance_->GetScene();
                atn::Vector3 direction(x, y, z);
                scene->GetLight(0)->SetDirection(direction);
                scene->GetLight(0)->SetColor(atn::Color(r, g, b, a));
            }
        } else if (strcmp(cell, "COLOR_MATRIX") == 0 && isLocked == 0) {
            atn::RenderConfig::ColorMatrix matrix = atn::RenderConfig::instance_->GetColorMatrix();
            matrix.ReadCsv(csv);
            atn::RenderConfig::instance_->SetColorMatrix(matrix);
        } else if (update != 0 && strcmp(cell, "CMD_DELETE") == 0) {
            int type = GetPartType(csv.GetNextCell());
            MapPartsBase* part = FindParts(type, csv.GetNextCell());
            if (part != 0) {
                DeleteParts(part);
            }
        } else {
            MapPartsBase* old = 0;
            if (update != 0) {
                int type = GetPartType(cell);
                old = FindParts(type, csv.GetNextCell());
                csv.Reset();
                cell = csv.GetNextCell();
            }
            MapPartsBase* part = CreatePart(this, cell, csv);
            if (part != 0) {
                AddParts(part);
                if (part->GetType() == MapPartsBase::TYPE_AREA) {
                    MapPartsArea* area = static_cast<MapPartsArea*>(part);
                    if (mAreas.size() != 0 && mBlendArea == 0) {
                        mBlendArea = MapPartsArea::SetTask(this, 6, area->mFile.GetName());
                    }
                    mAreas.push_back(area);
                }
                mFlags &= ~TASK_FLAG_QUERIED;
            }
            if (update != 0 && old != 0) {
                DeleteParts(old);
            }
        }
    } while (csv.NextLine());
}

void MapTask::SetCameraId(int cameraId, int frames, int cameraKind, const gs::CameraBox* box) {
    mCameraId = cameraId;
    if (frames >= 0) {
        mCameraFadeFrame = frames;
    } else {
        frames = mCameraFadeFrame;
    }
    GameCamera& camera = GameTask::instance_->GetCamera();
    if (mCameraFile.GetBuffer() != 0) {
        camera.ReadParams(mCameraFile.GetBuffer(), mCameraFile.GetSize(), cameraId, frames);
    }
    camera.mCameraBox = box;
    if (cameraKind == 1) {
        camera.SetRestoreMode(10);
    } else if (cameraKind == 2) {
        camera.SetRestoreMode(11);
    } else {
        camera.SetRestoreMode(0);
    }
}

void MapTask::SetHidingPartsVisible(int show, const atn::Vector3& position) {
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (show != 0) {
            part->MeltTask();
        } else if (part->IsHideBirdView(position)) {
            part->FreezeTask();
        }
    }
}

MapLocatorInstance* MapTask::FindLocator(const std::string& name) {
    unsigned int crc = atn::crc32(name.c_str());
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (part->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
            atn::SimpleArray<MapLocatorInstance*>& buildings =
                static_cast<MapPartsLocatorSet*>(part)->GetBuildings();
            for (int i = 0; i < (int)buildings.size(); i++) {
                if (crc == buildings[i]->mNameCrc) {
                    return buildings[i];
                }
            }
        }
    }
    return 0;
}

// Removed by the linker. Reconstructed from the text "vector length error" at 0x80757053, which stands between the
// texts of CreateParts and 0x804A06B4 and which no other function explains: a function here filled a vector. The name
// is in LastWorld_tools.rso, whose only caller gets a vector of MapPartsGimmickLoc* from it and calls SetAreaEffConfig
// for each. That it is the function of the text and the body are not proven.
std::vector<MapPartsGimmickLoc*> MapTask::GetMapGimmickLocatorSetList() {
    std::vector<MapPartsGimmickLoc*> list;
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (part->GetType() == MapPartsBase::TYPE_GIMMICK_LOC) {
            list.push_back(static_cast<MapPartsGimmickLoc*>(part));
        }
    }
    return list;
}

MapPartsBase* MapTask::FindParts(int type, const char* fileName) {
    if (type == -1) {
        return 0;
    }
    std::string title = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(fileName));
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (type == part->GetType()) {
            if (type == MapPartsBase::TYPE_MODEL) {
                const char* modelName = static_cast<MapPartsModel*>(part)->GetModel().GetName();
                std::string name = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(modelName));
                if (name == title) {
                    return part;
                }
            } else if (type == MapPartsBase::TYPE_LOCATOR_SET) {
                std::string name = atn::FileGetNameWithoutExtension(
                    atn::FileGetLeaf(static_cast<MapPartsLocatorSet*>(part)->GetName()));
                if (name == title) {
                    return part;
                }
            }
        }
    }
    return 0;
}

MapPartsBase* MapTask::FindParts(int type, unsigned int nameCrc) {
    if (type == -1) {
        return 0;
    }
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        if (type == part->GetType()) {
            if (type == MapPartsBase::TYPE_MODEL) {
                const char* modelName = static_cast<MapPartsModel*>(part)->GetModel().GetName();
                std::string name = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(modelName));
                if (nameCrc == atn::crc32(name.c_str())) {
                    return part;
                }
            } else if (type == MapPartsBase::TYPE_LOCATOR_SET) {
                std::string name = atn::FileGetNameWithoutExtension(
                    atn::FileGetLeaf(static_cast<MapPartsLocatorSet*>(part)->GetName()));
                if (nameCrc == atn::crc32(name.c_str())) {
                    return part;
                }
            }
        }
    }
    return 0;
}

void MapTask::SetPartsVisible(const char* name, int visible) {
    SetPartsVisible(atn::crc32(name), visible);
}

void MapTask::SetPartsVisible(unsigned int nameCrc, int visible) {
    for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
        part->SetVisibleByName(nameCrc, visible);
    }
}

void MapTask::ChangeArea(MapPartsArea* area) {
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        if (mAreas[i] == area) {
            ChangeArea(i, 1.0f, 0.0f);
            break;
        }
    }
}

void MapTask::ChangeArea(int index, float blend, float speed) {
    if (index < (int)mAreas.size()) {
        mLastAreaIndex = mAreaIndex;
        mAreaIndex = index;
        mAreaBlend = blend;
        mAreaBlendSpeed = speed;
        UpdateArea();
    }
}

void MapTask::UpdateArea() {
    MapPartsArea* current = mBlendArea;
    if (current == 0) {
        return;
    }
    if (mAreaIndex != mLastAreaIndex) {
        if (mAreaBlend >= 1.0f) {
            mAreaBlend = 1.0f;
            mLastAreaIndex = mAreaIndex;
        } else {
            for (unsigned int i = 0; i < current->mAreas.size(); i++) {
                MapArea* area = current->mAreas[i];
                const MapArea* from = mAreas[mLastAreaIndex]->mAreas[i];
                const MapArea* to = mAreas[mAreaIndex]->mAreas[i];
                area->mScene.GetAmbientLight() =
                    atn::Lerp(from->mScene.GetAmbientLight(), to->mScene.GetAmbientLight(), mAreaBlend);
                area->mScene.GetLightSurround() =
                    atn::Lerp(from->mScene.GetLightSurround(), to->mScene.GetLightSurround(), mAreaBlend);
                area->mScene.GetLight(0)->SetDirection(atn::Lerp(from->mScene.GetLight(0)->GetDirection(),
                                                                 to->mScene.GetLight(0)->GetDirection(), mAreaBlend));
                area->mScene.GetLight(0)->SetColor(
                    atn::Lerp(from->mScene.GetLight(0)->GetColor(), to->mScene.GetLight(0)->GetColor(), mAreaBlend));

                area->mScene.GetShadow() = to->mScene.GetShadow();
                area->mScene.GetShadow().mDirection =
                    atn::Lerp(from->mScene.GetShadow().mDirection, to->mScene.GetShadow().mDirection, mAreaBlend);
                area->mScene.GetShadow().mColor =
                    atn::Lerp(from->mScene.GetShadow().mColor, to->mScene.GetShadow().mColor, mAreaBlend);

                area->mScene.GetGodRay() = to->mScene.GetGodRay();
                area->mScene.GetGodRay().mColor =
                    atn::Lerp(from->mScene.GetGodRay().mColor, to->mScene.GetGodRay().mColor, mAreaBlend);
                area->mScene.GetGodRay().mPosition =
                    atn::Lerp(from->mScene.GetGodRay().mPosition, to->mScene.GetGodRay().mPosition, mAreaBlend);
                area->mScene.GetGodRay().mRadius =
                    atn::Lerp(from->mScene.GetGodRay().mRadius, to->mScene.GetGodRay().mRadius, mAreaBlend);

                area->mScene.GetFog() = to->mScene.GetFog();
                area->mScene.GetFog().mStart =
                    atn::Lerp(from->mScene.GetFog().mStart, to->mScene.GetFog().mStart, mAreaBlend);
                area->mScene.GetFog().mEnd =
                    atn::Lerp(from->mScene.GetFog().mEnd, to->mScene.GetFog().mEnd, mAreaBlend);
                area->mScene.GetFog().mColor =
                    atn::Lerp(from->mScene.GetFog().mColor, to->mScene.GetFog().mColor, mAreaBlend);

                for (int j = 0; j < 4; j++) {
                    area->mScene.GetColorMatrix().mRow[j] =
                        atn::Lerp(from->mScene.GetColorMatrix().mRow[j],
                                  to->mScene.GetColorMatrix().mRow[j], mAreaBlend);
                }

                area->mScene.GetRain().mEnabled = to->mScene.GetRain().mEnabled || from->mScene.GetRain().mEnabled;
                area->mScene.GetRain().mRate =
                    atn::Lerp(from->mScene.GetRain().mRate, to->mScene.GetRain().mRate, mAreaBlend);
                area->mScene.GetRain().mWarp =
                    atn::Lerp(from->mScene.GetRain().mWarp, to->mScene.GetRain().mWarp, mAreaBlend);

                area->mScene.GetHaze().mEnabled =
                    to->mScene.GetHaze().mEnabled || from->mScene.GetHaze().mEnabled;
                area->mScene.GetHaze().mWarp =
                    atn::Lerp(from->mScene.GetHaze().mWarp, to->mScene.GetHaze().mWarp, mAreaBlend);
                area->mScene.GetHaze().mScroll =
                    atn::Lerp(from->mScene.GetHaze().mScroll, to->mScene.GetHaze().mScroll, mAreaBlend);
                area->mScene.GetHaze().mScale =
                    atn::Lerp(from->mScene.GetHaze().mScale, to->mScene.GetHaze().mScale, mAreaBlend);
                area->mScene.GetHaze().mPosition =
                    atn::Lerp(from->mScene.GetHaze().mPosition, to->mScene.GetHaze().mPosition, mAreaBlend);
                area->mScene.GetHaze().mSize =
                    atn::Lerp(from->mScene.GetHaze().mSize, to->mScene.GetHaze().mSize, mAreaBlend);
                area->mScene.GetHaze().mFade =
                    atn::Lerp(from->mScene.GetHaze().mFade, to->mScene.GetHaze().mFade, mAreaBlend);

                for (unsigned int j = 0; j < area->mMatColors.size(); j++) {
                    area->mMatColors[j].mColor =
                        atn::Lerp(from->mMatColors[j].mColor, to->mMatColors[j].mColor, mAreaBlend);
                }
            }
            mAreaBlend += mAreaBlendSpeed;
        }
        SetPartsScenes();
    }
    const std::vector<MapArea*>& areas = mBlendArea->GetAreas();
    for (unsigned int i = 0; i < areas.size(); i++) {
        MapArea* from = mAreas[mLastAreaIndex]->mAreas[i];
        MapArea* to = mAreas[mAreaIndex]->mAreas[i];
        MapArea* area = areas[i];
        if (area->mRain != 0) {
            area->mRain->Blend(from->mRain, to->mRain, mAreaBlend);
        }
    }
}

void MapTask::LoadAreaFromFlags() {
    if (GameTask::instance_ != 0) {
        int index = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_AREA_INDEX);
        unsigned int packedBlend = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_AREA_BLEND);
        float blend = (int)(packedBlend >> 16) / 10000.0f;
        float speed = (int)(packedBlend & 0xFFFF) / 10000.0f;
        ChangeArea(index, blend, speed);
        atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->SetEnabled(
            GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_LAYER_4));
    }
}

void MapTask::SaveAreaToFlags() {
    if (GameTask::instance_ != 0) {
        int packedBlend = (unsigned int)(10000.0f * mAreaBlend) << 16 | (int)(10000.0f * mAreaBlendSpeed);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_AREA_INDEX, mAreaIndex, 0);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_AREA_BLEND, packedBlend, 0);
        GameTask::instance_->SetGlobalFlag(
            GLOBAL_FLAG_SAVED_LAYER_4,
            atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->IsEnabled(), 0);
    }
}
