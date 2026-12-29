#pragma once
#ifndef CHR_CONTROL_LADDER_H
#define CHR_CONTROL_LADDER_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x807815A8.
class ControlLadder : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_START = 0, STEP_CLIMBS = 1, STEP_END = 2 };
    ControlLadder(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801B9A54
    virtual int Execute();  // slot 1, 0x801B9DE4
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801BAC74
    virtual void UpdateMotionCallback();  // slot 14, 0x801BB138

private:
    atn::Vector3 mStartPosition;        // +0x08
    atn::Vector3 mGoalPosition;         // +0x14
    atn::Vector3 mDirection;            // +0x20, direction from the start to the end
    int mStep;                          // +0x2C, STEP_
    atn::Vector3 mMotionStartPosition;  // +0x30, start of the last motion
    atn::Vector3 mMotionGoalPosition;   // +0x3C, goal of the last motion
    int mIsUp;                          // +0x48, the owner climbs up, never read
    float mLeanOffset;                  // +0x4C, how far it leans aside for another player on the ladder
};

// Vtable 0x80781530.
class ControlAlleyWay : public ControlBase {
public:
    ControlAlleyWay(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801BB1C8
    virtual int Execute();  // slot 1, 0x801BB514

private:
    atn::Vector3 mStartPosition;  // +0x08
    atn::Vector3 mGoalPosition;   // +0x14
    atn::Vector3 mDirection;      // +0x20
    int mMoveTime;                // +0x2C, frames for the whole way and 3 more, never read
};

// Vtable 0x807814B8.
class ControlClimbDeck : public ControlBase {
public:
    ControlClimbDeck(CharaTask* owner, const atn::Vector3& rotation);  // 0x801BB8BC
    virtual int Execute();  // slot 1, 0x801BBBDC

private:
    int mFrame;                  // +0x08, frames since the start, never read
    atn::Vector3 mUnk0C;         // +0x0C, never used
    atn::Vector3 mGoalPosition;  // +0x18
};

// Vtable 0x80781440.
class ControlCrawling : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_START = 0, STEP_CRAWLS = 1, STEP_END = 2 };
    ControlCrawling(CharaTask* owner, const atn::Vector3& start, const atn::Vector3& end);  // 0x801BBC48
    virtual int Execute();  // slot 1, 0x801BBF84

private:
    atn::Vector3 mStartPosition;  // +0x08, only set by the constructor
    atn::Vector3 mGoalPosition;  // +0x14
    atn::Vector3 mDirection;     // +0x20
    int mMoveTime;               // +0x2C, frames for the whole way and 3 more, never read
    int mStep;                   // +0x30
};

}  // namespace chr

#endif  // CHR_CONTROL_LADDER_H
