#pragma once
#ifndef CHR_CONTROL_APPEAR_H
#define CHR_CONTROL_APPEAR_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077CEB8.
class ControlAppear : public ControlBase {
public:
    ControlAppear(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& offset);  // 0x801880D0
    virtual int Execute();  // slot 1, 0x801881C4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801883E8
    virtual void Cancel();   // slot 5, 0x80188BC4
    virtual void UpdateMotionCallback();  // slot 14, 0x801882EC

private:
    atn::Vector3 mPrevColliEnd;   // +0x08, end of the owner's capsule at the last update
    atn::Vector3 mStartPosition;  // +0x14
    atn::Vector3 mMove;           // +0x20, way of the whole motion
};

// Vtable 0x8077CE40.
class ControlAppearEnd : public ControlBase {
public:
    ControlAppearEnd(CharaTask* owner, int motionNo, float blend);  // 0x80188BD8
    virtual int Execute();  // slot 1, 0x80188C70
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80188D3C
};

// Vtable 0x8077CDC8.
class ControlAppearSkelton : public ControlBase {
public:
    ControlAppearSkelton(CharaTask* owner, const atn::Vector3& position);  // 0x8018906C
    virtual int Execute();  // slot 1, 0x8018910C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801891FC
    virtual void Cancel();  // slot 5, 0x801893F4

private:
    int mStep;   // +0x08
    int mTimer;  // +0x0C, timer, starts at 55
};

// Vtable 0x8077CD50.
class ControlAppearCoffin : public ControlBase {
public:
    ControlAppearCoffin(CharaTask* owner, const atn::Vector3& position);  // 0x80189444
    virtual int Execute();  // slot 1, 0x801894DC

private:
    int mTimer;  // +0x08, timer, starts at 60
};

}  // namespace chr

#endif  // CHR_CONTROL_APPEAR_H
