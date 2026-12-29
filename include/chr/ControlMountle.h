#pragma once
#ifndef CHR_CONTROL_MOUNTLE_H
#define CHR_CONTROL_MOUNTLE_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781B00.
class ControlMountle : public ControlBase {
public:
    // 0x801C041C. The vector and the number are copied to mDirection and mSpeed.
    ControlMountle(CharaTask* owner, const atn::Vector3& direction, float moveSpeed);
    virtual int Execute();  // slot 1, 0x801C074C
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801C0C08
    virtual void UpdateAttack();  // slot 22, 0x801C0C04, name descriptive

protected:
    atn::Vector3 mDirection;      // +0x08
    atn::Vector3 mStartPosition;  // +0x14
    float mSpeed;                 // +0x20
    float mRiseEndFrame;          // +0x24
    float mMoveStartFrame;        // +0x28
    float mMoveEndFrame;          // +0x2C
};

// Vtable 0x80781A80. sizeof 0x30 (0x80568E24).
class ControlMountleQuadruped : public ControlMountle {
public:
    // 0x801C0C70, moveSpeed is 2.5f at its only call.
    // Replaces mRiseEndFrame, mMoveStartFrame and mMoveEndFrame with 5.0f, -1.0f and 26.0f.
    ControlMountleQuadruped(CharaTask* owner, const atn::Vector3& direction, float moveSpeed);
    virtual void UpdateAttack();  // slot 22, 0x801C0D04
};

// Vtable 0x80781A08.
class ControlGuardMountle : public ControlBase {
public:
    ControlGuardMountle(CharaTask* owner, const atn::Vector3& direction);  // 0x801C0D80
    virtual int Execute();  // slot 1, 0x801C1084
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801C1518

private:
    atn::Vector3 mDirection;      // +0x08
    atn::Vector3 mStartPosition;  // +0x14
    float mSpeed;                 // +0x20
    float mFallSpeed;             // +0x24
};

// Vtable 0x80781990.
class ControlWallMountle : public ControlBase {
public:
    ControlWallMountle(CharaTask* owner, const atn::Vector3& direction, const atn::Vector3& position,
                       int fromJump);  // 0x801C1578
    virtual int Execute();  // slot 1, 0x801C1B50
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801C1DB4

private:
    atn::Vector3 mDirection;      // +0x08, direction to the wall
    atn::Vector3 mStartPosition;  // +0x14
    atn::Vector3 mWallPosition;   // +0x20, foot of the wall
    atn::Vector3 mGoalPosition;   // +0x2C, goal on the wall
    float mTime;                  // +0x38
};

// Vtable 0x80781918.
class ControlJump : public ControlBase {
public:
    ControlJump(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& direction);  // 0x801C1DCC
    virtual int Execute();  // slot 1, 0x801C2870
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801C2CC0
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801C2CA8

private:
    bool FindWall(atn::Vector3& move, const atn::Vector3& direction);  // looks for a wall to climb

    atn::Vector3 mDirection;      // +0x08
    atn::Vector3 mStartPosition;  // +0x14
    atn::Vector3 mGoalPosition;   // +0x20
    float mSpeed;                 // +0x2C
    bool mHasWall;                // +0x30, there is a wall to jump at
    bool mClimbWall;              // +0x31, the owner climbs the wall after the jump
    float mTime;                  // +0x34
    float mMotionLength;          // +0x38
};

}  // namespace chr

#endif  // CHR_CONTROL_MOUNTLE_H
