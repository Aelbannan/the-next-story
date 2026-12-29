#pragma once
#ifndef GMK_CHARALIGHT_H
#define GMK_CHARALIGHT_H

#include "GimmickCommon.h"
#include "atn/CoverageMap.h"
#include "atn/Vector2.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x1A0 (allocation in CharaLight::SetTask). Vtable 0x8078E2A8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class CharaLight : public GimmickCommon {
public:
    // Light of one state, debug label "StateParam:%d". sizeof 0x0C. The name is descriptive.
    struct StateParam {
        StateParam() : mChangeTime(0.0f), mSize(0.0f, 0.0f) {}

        float mChangeTime;   // +0x00, csv PARAM
        atn::Vector2 mSize;  // +0x04, debug labels "SizeX" and "SizeZ"
    };

    CharaLight(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80422684
    virtual ~CharaLight();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static CharaLight* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80422610

private:
    const gs::GimmickPoint* mPoint;  // +0xF4
    atn::CoverageMap mLight;         // +0xF8
    CharaTask* mChara;               // +0x148
    int mTimer;                      // +0x14C
    float mFlickerAngle;             // +0x150
    StateParam mStateParam[5];       // +0x154
    atn::Vector2 mPrevSize;          // +0x190, previous size
    atn::Vector2 mSize;              // +0x198, debug labels "SizeX" and "SizeZ"
};

}  // namespace gmk

#endif  // GMK_CHARALIGHT_H
