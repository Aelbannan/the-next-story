#pragma once
#ifndef CHR_CONTROL_CAUGHT_H
#define CHR_CONTROL_CAUGHT_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077F210.
class ControlCaught : public ControlBase {
public:
    // 0x801A2290
    ControlCaught(CharaTask* owner, atn::Matrix3x4* node, int releaseSwingCount, int motionNo, int releaseMotionNo);
    virtual int Execute();  // slot 1, 0x801A2414
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A24E4
    virtual void Cancel();  // slot 5, 0x801A24E0

    atn::Matrix3x4* mHolderNode;  // +0x08, node that holds the owner, 0x801A23F0; never read
    int mRestSwingCount;   // +0x0C, constructor argument 3; the Ivy lets go when it is used up (0x80312CA8)
    int mMotionNo;         // +0x10, motion, 0x801A22CC
    int mReleaseMotionNo;  // +0x14, motion, 0x801A22D0
    bool mLeverEnabled;    // +0x18, 0x801A22D4
    bool mReleaseEnabled;  // +0x19, 0x801A22D8
    bool mShowLever;       // +0x1A, 0x801A22DC
};

// Vtable 0x8077F1A0.
class ControlRelease : public ControlBase {
public:
    ControlRelease(CharaTask* owner, int motionNo);  // 0x801A2A48
    virtual int Execute();  // slot 1, 0x801A2B58

private:
    int mDead;  // +0x08, the owner is dead
};

}  // namespace chr

#endif  // CHR_CONTROL_CAUGHT_H
