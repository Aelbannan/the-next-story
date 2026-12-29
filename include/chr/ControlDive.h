#pragma once
#ifndef CHR_CONTROL_DIVE_H
#define CHR_CONTROL_DIVE_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80780608.
class ControlDive : public ControlBase {
public:
    ControlDive(CharaTask* owner, const atn::Vector3& direction);  // 0x801B0D88
    virtual int Execute();  // slot 1, 0x801B0ED0
    virtual void Cancel();  // slot 5, 0x801B11A8

private:
    atn::Vector3 mDirection;  // +0x08
    atn::Vector3 mStartRotation;  // +0x14, rotation of the owner at the start, never read
};

// Vtable 0x80780590.
class ControlSwatTurn : public ControlBase {
public:
    ControlSwatTurn(CharaTask* owner, const atn::Vector3& goal, int hidePointNo);  // 0x801B11BC
    virtual int Execute();  // slot 1, 0x801B1230
    virtual bool EnableControlMotion() { return true; }  // slot 13, 0x801B26C0

private:
    atn::Vector3 mTargetPosition;  // +0x08
    int mHidePointNo;              // +0x14, hide point that the turn goes to
    int mTime;                     // +0x18
};

// Vtable 0x80780518.
class ControlCoverSlip : public ControlBase {
public:
    ControlCoverSlip(CharaTask* owner);  // 0x801B151C
    virtual int Execute();  // slot 1, 0x801B1624

private:
    atn::Vector3 mDirection;  // +0x08
    int mTime;                // +0x14
};

// Vtable 0x807804A0.
class ControlStool : public ControlBase {
public:
    ControlStool(CharaTask* owner);  // 0x801B192C
    virtual int Execute();  // slot 1, 0x801B19C8

private:
    int mTimer;  // +0x08, timer, starts at 30
};

// Vtable 0x80780428.
class ControlSwapPos : public ControlBase {
public:
    // Values of mTurnState. Names descriptive.
    enum { TURN_UNDECIDED = 0, TURN_TURNS = 1, TURN_STRAIGHT = 2 };
    ControlSwapPos(CharaTask* owner, const atn::Vector3& direction);  // 0x801B19E4
    virtual int Execute();  // slot 1, 0x801B1AAC

private:
    atn::Vector3 mDirection;  // +0x08
    int mTurnState;           // +0x14, TURN_
};

// Vtable 0x807803B0.
class ControlBackStep : public ControlBase {
public:
    ControlBackStep(CharaTask* owner, const atn::Vector3& goal, int adjustGoal);  // 0x801B1F4C
    virtual int Execute();  // slot 1, 0x801B22AC
    virtual void Cancel();  // slot 5, 0x801B242C

private:
    atn::Vector3 mGoalPosition;   // +0x08, position to return to
    atn::Vector3 mStartPosition;  // +0x14
    float mTimer;                 // +0x20
};

// Vtable 0x80780338.
class ControlWarp : public ControlBase {
public:
    ControlWarp(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& rotation);  // 0x801B2480
    virtual int Execute();  // slot 1, 0x801B2560
    virtual void Cancel();  // slot 5, 0x801B26A4

private:
    atn::Vector3 mGoalPosition;  // +0x08, new position
    atn::Vector3 mGoalRotation;  // +0x14, new rotation
    int mStep;                   // +0x20, step: 0, 1
};

}  // namespace chr

#endif  // CHR_CONTROL_DIVE_H
