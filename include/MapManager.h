#pragma once
#ifndef MAPMANAGER_H
#define MAPMANAGER_H

#include "MapPartsArea.h"
#include "atn/Color.h"
#include "atn/Sphere.h"
#include "atn/Task.h"
#include "atn/static_vector.h"
#include "std/vector.h"

#include <boost/function.hpp>

class MapTask;

// sizeof 0x160 (allocation in MapManager::SetTask). Primary vtable 0x807901E8, instance pointer 0x8087F558.
// The names of the members are descriptive, unless a comment says something else.
class MapManager : public atn::Task {
public:
    explicit MapManager(atn::Task* parent);  // inlined in SetTask
    virtual ~MapManager();       // 0x80491324
    virtual bool Query();        // 0x80491414

    static MapManager* SetTask(atn::Task* parent);  // 0x80490EB8, creates and returns instance_
    void AddMap(MapTask* map);                      // 0x80491418
    void RemoveMap(MapTask* map);                   // 0x80491440

    void AddArea(MapPartsArea* area);               // removed by the linker, see the source

    // Scene of the area that the sphere touches, for atn::RenderManager.
    static atn::Scene* FindSceneCallback(atn::Sphere sphere, void*);  // 0x804914BC, name descriptive
    // Inlined in FindSceneCallback (second atn::Sphere copy on the stack); the name is descriptive.
    atn::Scene* FindScene(atn::Sphere sphere) {
        MapArea* area = FindArea(sphere);
        if (area != 0) {
            return &area->mScene;
        }
        return 0;
    }

    // Calls a function for every area; its second argument is the second one here.
    typedef boost::function<void(MapArea*, void*)> AreaCallback;
    void ForEachArea(const AreaCallback& callback, void*);  // 0x80491528, name descriptive

    MapArea* FindArea(atn::Sphere sphere);  // 0x804918A4
    // 0x80491D50, name descriptive: value 2 of the area, or ones
    atn::Color GetMagicColor(const atn::Sphere& sphere);
    // 0x80491DF8, name descriptive: value 3 of the area, or ones
    atn::Color GetMagicCircleColor(const atn::Sphere& sphere);

    // Inlined in CharaTask::Update, the name is descriptive.
    const atn::static_vector<MapTask*, 64>& GetMaps() const { return mMapTasks; }
    void SetMapType(int mapType) { mMapType = mapType; }  // inlined in GameTask::PauseGame
    unsigned int GetMapCount() const { return mMapTasks.size(); }
    MapTask* GetMap(int index) const { return mMapTasks[index]; }

    static MapManager* GetInstance() { return instance_; }  // weak at 0x804814E8

    static MapManager* instance_;  // 0x8087F558

    atn::static_vector<MapTask*, 64> mMapTasks;  // +0x048
    int mMapType;  // +0x14C, type of the maps to search; MAP_TYPE_WORLD: all but MAP_TYPE_6
    std::vector<MapPartsArea*> mAreas;           // +0x150
    int mUnk15C;                                 // +0x15C, not initialised, never used
};

#endif  // MAPMANAGER_H
