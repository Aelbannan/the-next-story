#pragma once
#ifndef CHR_CONTROL_ONE_MOTION_H
#define CHR_CONTROL_ONE_MOTION_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781CE8.
class ControlOneMotion : public ControlBase {
public:
    // 0x801C3DCC
    ControlOneMotion(CharaTask* owner, int motionNo, int loop, int time, float startFrame, float endFrame);
    virtual int Execute();  // slot 1, 0x801C3F54

private:
    float mEndFrame;  // +0x08
    int mLoop;        // +0x0C
    int mLoopTime;    // +0x10
    int mTime;        // +0x14
};

// Vtable 0x80781C70.
class ControlOneMotionTarget : public ControlBase {
public:
    ControlOneMotionTarget(CharaTask* owner, int motionNo, const atn::Matrix3x4* target, int loop);  // 0x801C3FB0
    virtual int Execute();  // slot 1, 0x801C40A4

private:
    const atn::Matrix3x4* mTargetMatrix;  // +0x08
};

// Vtable 0x80781BF8.
class ControlOneMotionTransition : public ControlBase {
public:
    ControlOneMotionTransition(CharaTask* owner, int motionNo, const atn::Vector3& offset);  // 0x801C43F0
    virtual int Execute();  // slot 1, 0x801C4500

private:
    atn::Vector3 mStartPosition;  // +0x08
    atn::Vector3 mMove;           // +0x14
};

}  // namespace chr

#endif  // CHR_CONTROL_ONE_MOTION_H
