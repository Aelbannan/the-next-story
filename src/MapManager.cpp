#include "MapManager.h"

#include "AreaEffConfig.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/RenderManager.h"

MapManager* MapManager::instance_;

MapManager* MapManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) MapManager(parent);
    }
    return instance_;
}

MapManager::MapManager(atn::Task* parent) : atn::Task(parent), mMapType(MapTask::MAP_TYPE_WORLD) {
    atn::RenderManager::instance_->SetSceneCallback(FindSceneCallback, this);
}

MapManager::~MapManager() {
    instance_ = 0;
    atn::RenderManager::instance_->SetSceneCallback(atn::RenderManager::SceneCallback(), 0);
}

bool MapManager::Query() {
    return IsChildTaskAllQueried();
}

void MapManager::AddMap(MapTask* map) {
    mMapTasks.push_back(map);
}

void MapManager::RemoveMap(MapTask* map) {
    MapTask** it = std::find(mMapTasks.begin(), mMapTasks.end(), map);
    if (it != mMapTasks.end()) {
        mMapTasks.erase(it);
    }
}

// Removed by the linker. Reconstructed from the text "vector length error" at 0x807566C5, which only a vector that
// grows brings into this file, and from mAreas, which is read here but filled nowhere. The name and the parameter are
// in LastWorld_tools.rso, where ViewArea adds its area with it and takes it out again with DeleteArea; the body is not
// proven.
void MapManager::AddArea(MapPartsArea* area) {
    mAreas.push_back(area);
}

atn::Scene* MapManager::FindSceneCallback(atn::Sphere sphere, void* arg) {
    return static_cast<MapManager*>(arg)->FindScene(sphere);
}

void MapManager::ForEachArea(const AreaCallback& callback, void* arg) {
    for (MapTask** it = mMapTasks.begin(); it != mMapTasks.end(); ++it) {
        MapTask* map = *it;
        if (mMapType == MapTask::MAP_TYPE_WORLD && map->GetMapType() == MapTask::MAP_TYPE_6) {
            continue;
        }
        if (mMapType != MapTask::MAP_TYPE_WORLD && mMapType != map->GetMapType()) {
            continue;
        }
        if (map->mIsTown != 0) {
            continue;
        }
        if (MP::Manager2::instance_ != 0 && map->GetMapType() == MapTask::MAP_TYPE_WORLD) {
            continue;
        }
        MapPartsArea* area = map->GetCurrentArea();
        if (area == 0) {
            continue;
        }
        for (std::vector<MapArea*>::iterator areaIt = area->mAreas.begin(); areaIt != area->mAreas.end(); areaIt++) {
            callback(*areaIt, arg);
        }
    }

    for (unsigned int i = 0; i < mAreas.size(); ++i) {
        MapPartsArea* area = mAreas[i];
        if (area == 0) {
            continue;
        }
        for (std::vector<MapArea*>::iterator areaIt = area->mAreas.begin(); areaIt != area->mAreas.end(); areaIt++) {
            callback(*areaIt, arg);
        }
    }
}

MapArea* MapManager::FindArea(atn::Sphere sphere) {
    if (mMapType != MapTask::MAP_TYPE_WORLD) {
        for (MapTask** it = mMapTasks.begin(); it != mMapTasks.end(); ++it) {
            MapTask* map = *it;
            if (mMapType == map->GetMapType()) {
                MapPartsArea* area = map->GetCurrentArea();
                if (area != 0) {
                    return area->mAreas[0];
                }
            }
        }
    } else {
        for (MapTask** it = mMapTasks.begin(); it != mMapTasks.end(); ++it) {
            MapTask* map = *it;
            if (map->GetMapType() != MapTask::MAP_TYPE_6 && map->mIsTown == 0 &&
                (MP::Manager2::instance_ == 0 || map->GetMapType() != MapTask::MAP_TYPE_WORLD) &&
                map->mBox.IsCenterInside(sphere)) {
                MapPartsArea* area = map->GetCurrentArea();
                if (area != 0) {
                    MapArea* found = area->FindArea(sphere);
                    if (found != 0) {
                        return found;
                    }
                }
            }
        }

        if (GameTask::instance_ != 0) {
            MapTask* map = GameTask::instance_->GetCurrentMap();
            if (map != 0 && map->mAreaIndex != 0) {
                MapPartsArea* area = map->GetCurrentArea();
                if (area != 0 && !area->mAreas.empty() && map->mIsTown == 0) {
                    return area->mAreas[0];
                }
                for (MapTask** it = mMapTasks.begin(); it != mMapTasks.end(); ++it) {
                    MapTask* other = *it;
                    if (other->GetMapType() != MapTask::MAP_TYPE_6 && other->mIsTown == 0) {
                        MapPartsArea* otherArea = other->GetCurrentArea();
                        if (otherArea != 0 && !otherArea->mAreas.empty()) {
                            return otherArea->mAreas[0];
                        }
                    }
                }
            }
        }
    }

    for (unsigned int i = 0; i < mAreas.size(); ++i) {
        MapPartsArea* area = mAreas[i];
        if (area != 0) {
            MapArea* found = area->FindArea(sphere);
            if (found != 0) {
                return found;
            }
        }
    }

    float squareRadius = sphere.mRadius * sphere.mRadius;
    for (unsigned int i = 0; i < mAreas.size(); ++i) {
        MapPartsArea* area = mAreas[i];
        if (area != 0) {
            for (std::vector<MapArea*>::iterator it = area->mAreas.begin(); it != area->mAreas.end(); it++) {
                for (unsigned int j = 0; j < (*it)->mBoxes.size(); ++j) {
                    const atn::AABB& box = (*it)->mBoxes[j];
                    float min = (box.mMin - sphere.mCenter).GetSquareLength();
                    float max = (box.mMax - sphere.mCenter).GetSquareLength();
                    if (min < squareRadius && max < squareRadius) {
                        return *it;
                    }
                }
            }
        }
    }
    return 0;
}

atn::Color MapManager::GetMagicColor(const atn::Sphere& sphere) {
    MapArea* area = FindArea(sphere);
    if (area != 0 && area->mEffConfig != 0) {
        return *area->mEffConfig->GetColor(2, 0);
    }
    return atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
}

atn::Color MapManager::GetMagicCircleColor(const atn::Sphere& sphere) {
    MapArea* area = FindArea(sphere);
    if (area != 0 && area->mEffConfig != 0) {
        return *area->mEffConfig->GetColor(3, 0);
    }
    return atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
}
