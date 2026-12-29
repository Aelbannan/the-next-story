#pragma once
#ifndef CHR_CONTROL_CLIFFHANG_H
#define CHR_CONTROL_CLIFFHANG_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077FB68.
class ControlCliffhang : public ControlBase {
public:
    // Values of mDirection. Names descriptive.
    enum { DIRECTION_UP = 1, DIRECTION_DOWN = 2, DIRECTION_LEFT = 3, DIRECTION_RIGHT = 4 };
    // Values of mStep. Names descriptive.
    enum { STEP_START = 0, STEP_HANGS = 1, STEP_END = 2 };
    // Bits of mFlags, those of gs::Command::COMMAND_TERRAIN_INTERACTION. Names descriptive.
    enum {
        FLAG_OTHER_MOTIONS = 2,
        FLAG_CLIMB_UP = 4,       // behind the last point
        FLAG_FAST = 8,
        FLAG_DROP_DOWN = 0x10    // the player can let go
    };
    ControlCliffhang(CharaTask* owner, int pointId, int flags, float angle);  // 0x801AAB64
    virtual int Execute();  // slot 1, 0x801AAC48
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AB294
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801AC2FC

private:
    void StartPoint(int pointId, int useAngle, float angle);  // 0x801AB6B8, starts to move along the point
    // 0x801AB9E4, reads the way of the point, 0 if there is none
    int LoadPoint(int pointId);
    int GetInputDirection();                                  // 0x801AC14C, DIRECTION_, -1 without input

    int mMoving;                  // +0x08
    int mFinished;                // +0x0C
    int mDirection;               // +0x10, DIRECTION_
    atn::Vector3 mFromPosition;   // +0x14
    atn::Vector3 mToPosition;     // +0x20
    int mPointId;                 // +0x2C
    int mNextPointId;             // +0x30
    atn::Vector3 mPointRotation;  // +0x34
    int mUsePointRotation;        // +0x40
    int mMotionNos[5];            // +0x44
    float mMotionLengths[5];      // +0x58
    float mMoveLength;            // +0x6C
    int mMoveForward;             // +0x70
    float mRate;                  // +0x74, place between mFromPosition and mToPosition, 0 to 1
    int mAutoMove;                // +0x78
    int mStep;                    // +0x7C
    unsigned int mFlags;          // +0x80, constructor argument flags
    atn::Vector3 mStartPosition;  // +0x84
    float mTurnStep;              // +0x90
    int mDropDown;                // +0x94
    int mUseOtherMotions;         // +0x98
};

}  // namespace chr

#endif  // CHR_CONTROL_CLIFFHANG_H
