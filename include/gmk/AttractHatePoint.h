#pragma once
#ifndef GMK_ATTRACTHATEPOINT_H
#define GMK_ATTRACTHATEPOINT_H

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x128 (allocation in AttractHatePoint::SetTask). Vtable 0x8078E210.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class AttractHatePoint : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,     // Execute calls Start
        STATE_OFF = 1,
        STATE_READY = 2,
        STATE_ATTRACT = 3,  // a player used it
        STATE_WAIT = 4      // until it can be used again
    };
    AttractHatePoint(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point), mIsPlayerNear(0) {
        mState = STATE_INIT;
    }
    virtual ~AttractHatePoint();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static AttractHatePoint* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80421AB8

private:
    const gs::GimmickPoint* mPoint;  // +0xF4
    atn::EfpFile mEfpOn;             // +0xF8
    atn::SoundHandle mSoundHandle;   // +0x104
    atn::EfpFile mEfpAttract;        // +0x108
    atn::EfpFile mEfpWait;           // +0x114
    float mCheckRadius;              // +0x120, debug label "check_radius"
    int mIsPlayerNear;               // +0x124
};

}  // namespace gmk

#endif  // GMK_ATTRACTHATEPOINT_H
