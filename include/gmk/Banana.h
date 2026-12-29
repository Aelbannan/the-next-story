#pragma once
#ifndef GMK_BANANA_H
#define GMK_BANANA_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x4E8 (allocation in Banana::SetTask). Vtable 0x8078DA80.
// States: 1 off, 2 lies on the ground, 3 flies away, 4 waits to come back.
class Banana : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,
        STATE_OFF = 1,
        STATE_ON_GROUND = 2,
        STATE_FLY = 3,        // a character slipped on it
        STATE_WAIT = 4        // until it comes back
    };
    Banana(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mModel(1, 0x20), mPoint(point), mTimer(0) {
        mState = STATE_INIT;
    }
    virtual ~Banana();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static Banana* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x804166B0

private:
    atn::Model mModel;               // +0xF4
    const gs::GimmickPoint* mPoint;  // +0x4C4
    int mTimer;                      // +0x4C8
    atn::Vector3 mVelocity;          // +0x4CC, per frame
    atn::Vector3 mRotVelocity;       // +0x4D8, per frame
};

}  // namespace gmk

#endif  // GMK_BANANA_H
