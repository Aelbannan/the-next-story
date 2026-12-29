#pragma once
#ifndef CHR_CONTROL_RIDE_H
#define CHR_CONTROL_RIDE_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781F70.
class ControlRide : public ControlBase {
public:
    ControlRide(CharaTask* owner, CharaTask* target) : ControlBase(owner), mBeast(target), mStep(0) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_RIDE);
    }
    virtual int Execute();  // slot 1, 0x801C6F90
    virtual void Cancel();  // slot 5, 0x801C702C

private:
    CharaTask* mBeast;  // +0x08
    int mStep;          // +0x0C, step: 0, 1, 2
};

// Vtable 0x80781EF8.
class ControlRideBeast : public ControlBase {
public:
    ControlRideBeast(CharaTask* owner, CharaTask* beast);  // 0x801C706C
    virtual int Execute();  // slot 1, 0x801C71A8
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801C7390
    virtual void Cancel();  // slot 5, 0x801C7350

private:
    CharaTask* mRider;            // +0x08, the owner
    CharaTask* mBeast;            // +0x0C
    atn::Vector3 mStartPosition;  // +0x10
    atn::Vector3 mSeatPosition;   // +0x1C
    atn::Vector3 mStartRotation;  // +0x28
    atn::Vector3 mBeastRotation;  // +0x34
};

}  // namespace chr

#endif  // CHR_CONTROL_RIDE_H
