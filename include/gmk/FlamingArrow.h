#pragma once
#ifndef GMK_FLAMINGARROW_H
#define GMK_FLAMINGARROW_H

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x2490 (allocation in FlamingArrow::SetTask). Vtable 0x8078DB10.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class FlamingArrow : public GimmickCommon {
public:
    // sizeof 0x3EC. Constructor 0x80417098, destructor 0x804170D8.
    struct Arrow {
        // Values of mState. Names descriptive.
        enum { STATE_FREE = 0, STATE_FLY = 1, STATE_STUCK = 2, STATE_FADE = 3 };
        Arrow() : mModel(0, 1), mState(STATE_FREE) {}

        atn::Model mModel;       // +0x00
        int mState;              // +0x3D0
        atn::Vector3 mPosition;  // +0x3D4
        atn::Vector3 mVelocity;  // +0x3E0
    };

    FlamingArrow(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mPoint(point), mShootTimer(0), mModel(8, 1) {
        mState = 0;
    }
    virtual ~FlamingArrow();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static FlamingArrow* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80416F74

private:
    Arrow* FindFreeArrow();  // 0x8041762C, name descriptive

    const gs::GimmickPoint* mPoint;  // +0xF4
    int mShootTimer;                 // +0xF8
    atn::Model mModel;               // +0xFC
    Arrow mArrows[8];                // +0x4CC
    atn::EfpFile mEfpShoot;          // +0x242C
    atn::EfpFile mEfpArrow;          // +0x2438
    atn::EfpFile mEfpBurnout[3];     // +0x2444
    atn::EfpFile mEffHit[3];         // +0x2468
    unsigned char mUnk248C[4];       // +0x248C, never used
};

}  // namespace gmk

#endif  // GMK_FLAMINGARROW_H
