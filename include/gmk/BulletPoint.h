#pragma once
#ifndef GMK_BULLETPOINT_H
#define GMK_BULLETPOINT_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x100 (allocation in BulletPoint::SetTask). Vtable 0x8078DD20.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class BulletPoint : public GimmickCommon {
public:
    BulletPoint(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point), mShootTimer(0) {
        mState = 0;
        mLoadState = LOAD_STATE_DONE;
    }
    virtual ~BulletPoint();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static BulletPoint* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8041B970

private:
    const gs::GimmickPoint* mPoint;  // +0xF4
    int mShootTimer;                 // +0xF8
    unsigned char mUnkFC[4];         // +0xFC, never used
};

}  // namespace gmk

#endif  // GMK_BULLETPOINT_H
