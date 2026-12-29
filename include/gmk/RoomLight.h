#pragma once
#ifndef GMK_ROOMLIGHT_H
#define GMK_ROOMLIGHT_H

#include "GimmickCommon.h"
#include "atn/CoverageMap.h"
#include "atn/Vector2.h"

namespace gmk {

// sizeof 0x160 (allocation in RoomLight::SetTask). Vtable 0x8078E048.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class RoomLight : public GimmickCommon {
public:
    // sizeof 0x54. Argument of gmk::SetAreaCloudMap, which gives it to every area of the maps. The two null checks in
    // 0x8042000C show that it is an object of its own. The name is descriptive.
    struct LightParam {
        atn::CoverageMap mLight;  // +0x00
        int mCloudTargets;        // +0x50, -1, 2 with the word "BACKGROUND"
    };

    RoomLight(atn::Task* parent, int id, int no);  // inlined in SetTask
    virtual ~RoomLight();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* parent);

    static RoomLight* SetTask(atn::Task* parent, int id, int no);  // 0x8041FF08

private:
    float mChangeTime;       // +0xF4, csv PARAM
    int mTimer;              // +0xF8
    LightParam mLightParam;  // +0xFC
    atn::Vector2 mMaxSize;   // +0x150, debug label "MaxSize"
    atn::Vector2 mDefSize;   // +0x158
};

}  // namespace gmk

#endif  // GMK_ROOMLIGHT_H
