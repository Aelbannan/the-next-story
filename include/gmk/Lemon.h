#pragma once
#ifndef GMK_LEMON_H
#define GMK_LEMON_H

#include "GimmickCommon.h"
#include "atn/ModelInstance.h"
#include "gs/GimmickPoint.h"

namespace atn {
struct ColliResult;
}  // namespace atn

namespace gmk {

// sizeof 0x1A0 (allocation in Lemon::SetTask). Vtable 0x8078D9E0.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Lemon : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,       // Execute calls Start
        STATE_HIDDEN = 1,
        STATE_ON_GROUND = 2,
        STATE_KICK = 3,       // order: rolls away from a character
        STATE_STOPPED = 4     // drawn, but does not move
    };
    Lemon(atn::Task* parent, int id, int no);  // inlined in SetTask
    virtual ~Lemon();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);

    static Lemon* SetTask(atn::Task* parent, int id, int no);  // 0x8041524C
    static Lemon* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8041537C

    void SetVelocity(const atn::Vector3& value) { mVelocity = value; }

private:
    void Move();
    int CheckHit(atn::ColliResult* result, const atn::Vector3& start, const atn::Vector3& move, float radius);

    atn::ModelInstance mModel;  // +0xF4
    atn::Vector3 mVelocity;     // +0x17C, set by gmk::LemonBucket
    float mRadius;              // +0x188, csv PARAM
    float mBounceRate;          // +0x18C, csv PARAM
    float mSlideRate;           // +0x190, csv PARAM
    int mUnk194;                // +0x194, never read
    int mUnk198;                // +0x198, -1, only set by the constructor
    unsigned char mUnk19C[4];   // +0x19C, never used
};

}  // namespace gmk

#endif  // GMK_LEMON_H
