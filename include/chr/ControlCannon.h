#pragma once
#ifndef CHR_CONTROL_CANNON_H
#define CHR_CONTROL_CANNON_H

#include "chr/ControlMoveCursor.h"

namespace gmk {
class Cannonball;
}

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077F0D0.
class ControlCannonLift : public ControlBase {
public:
    ControlCannonLift(CharaTask* owner, gmk::Cannonball* ball);  // 0x801A0BA8
    virtual int Execute();  // slot 1, 0x801A0C54
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A10CC
    virtual void Cancel();  // slot 5, 0x801A1548

private:
    gmk::Cannonball* mBall;  // +0x08
    bool mAimNext;           // +0x0C, the aiming follows
    bool mRequested;         // +0x0D, the ball has been requested from the network
    bool mPending;           // +0x0E, the request has not been released yet
};

// Vtable 0x8077F058.
class ControlCannonThrow : public ControlBase {
public:
    ControlCannonThrow(CharaTask* owner, const atn::Vector3& target, float radius);  // 0x801A17A4
    virtual int Execute();  // slot 1, 0x801A1854

private:
    atn::Vector3 mTargetPosition;  // +0x08
    float mRadius;                 // +0x14
};

// Vtable 0x8077EFD8.
class ControlCannonTarget : public ControlMoveCursor {
public:
    explicit ControlCannonTarget(CharaTask* owner);  // 0x801A1BE4, sizeof 0x30
    virtual int Execute();  // slot 1, 0x801A1D9C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A2058

private:
    float mRadius;   // +0x28
    int mThrowNext;  // +0x2C, the throw follows
};

}  // namespace chr

#endif  // CHR_CONTROL_CANNON_H
