#pragma once
#ifndef GMK_REINFORCEPOINT_H
#define GMK_REINFORCEPOINT_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x110 (allocation in ReinforcePoint::SetTask). Vtable 0x8078CDF8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class ReinforcePoint : public GimmickCommon {
public:
    // Bits of gs::GimmickPoint::mIntParams[2]: how the point starts. Names descriptive.
    enum { START_ACTIVE = 1, START_REQUEST = 2 };

    ReinforcePoint(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo),
          mPoint(point),
          mChara(0),
          mReinforceTimer(0),
          mReinforceRequest(0),
          mDeadCount(0),
          mIsDeadCounted(0),
          mReinforceCount(0) {
        mState = 0;
        mLoadState = LOAD_STATE_FILE;
    }
    virtual ~ReinforcePoint();
    virtual bool Query();
    virtual void Execute();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual int GetInfo(int kind);

    static ReinforcePoint* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803F9420

private:
    const gs::GimmickPoint* mPoint;  // +0xF4
    CharaTask* mChara;               // +0xF8
    int mReinforceTimer;             // +0xFC
    unsigned int mReinforceRequest;  // +0x100
    int mDeadCount;                  // +0x104
    int mIsDeadCounted;              // +0x108
    int mReinforceCount;             // +0x10C
};

}  // namespace gmk

#endif  // GMK_REINFORCEPOINT_H
