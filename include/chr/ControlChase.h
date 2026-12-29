#pragma once
#ifndef CHR_CONTROL_CHASE_H
#define CHR_CONTROL_CHASE_H

#include "chr/ControlBase.h"

class ChaserGuard;

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077FA48.
class ControlChaseCaught : public ControlBase {
public:
    ControlChaseCaught(CharaTask* owner, CharaTask* chaser, int releaseSwingCount, int time);  // 0x801A77BC
    virtual int Execute();  // slot 1, 0x801A7870
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A7A94

private:
    CharaTask* mChaser;      // +0x08, who holds it
    int mReleaseSwingCount;  // +0x0C, word of the config file: "releaseSwingCount"
    int mCapturedTime;       // +0x10, word of the config file: "capturedTime"
};

// Vtable 0x8077F9D0.
class ControlChaseHeld : public ControlBase {
public:
    ControlChaseHeld(CharaTask* owner, CharaTask* chaser, int releaseSwingCount, int time);  // 0x801A7DC8
    virtual int Execute();  // slot 1, 0x801A7E8C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A8080

private:
    CharaTask* mChaser;      // +0x08, who holds it
    int mReleaseSwingCount;  // +0x0C, "releaseSwingCount" of the config file: how often the stick has to be moved to
                             // get free, 0: no help
    int mTimer;              // +0x10, frames until it is let go
    int mSwingCount;         // +0x14, how often the stick was moved
    int mUnk18;              // +0x18, 30, never read
    int mUnk1C;              // +0x1C, 90, never read
};

// Vtable 0x8077F958.
class ControlChaseRelease : public ControlBase {
public:
    // Only inlined in the game.
    ControlChaseRelease(CharaTask* owner) : ControlBase(owner) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_RELEASE);
        mOwner->SetAttachMatrix(0);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_PMN_12C_00, 0.0f, 0, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801A8420
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A84AC
};

// Vtable 0x8077F8E0.
class ControlChaseCatch : public ControlBase {
public:
    ControlChaseCatch(CharaTask* owner, CharaTask* caughtChara);  // 0x801A9A94
    virtual int Execute();  // slot 1, 0x801A9B80
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A9E94

private:
    CharaTask* mCaughtChara;  // +0x08
};

// Vtable 0x8077F868.
class ControlChaseHold : public ControlBase {
public:
    // Only inlined in the game.
    ControlChaseHold(CharaTask* owner, CharaTask* caughtChara) : ControlBase(owner), mCaughtChara(caughtChara) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_HOLD);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_PMN_12B_01, 0.0f, 1, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801AA230
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AA550

private:
    CharaTask* mCaughtChara;  // +0x08
};

// Vtable 0x8077F7F0.
class ControlChaseReleased : public ControlBase {
public:
    // Only inlined in the game.
    ControlChaseReleased(CharaTask* owner, CharaTask* caughtChara) : ControlBase(owner), mCaughtChara(caughtChara) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_CHASE_HOLD);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_PMN_12C_01, 0.0f, 0, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801AA8EC
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AA94C

private:
    CharaTask* mCaughtChara;  // +0x08, only set by the constructor
};

// Vtable 0x8077F778.
class ControlChaseAssist : public ControlBase {
public:
    ControlChaseAssist(CharaTask* owner);  // 0x801A880C
    virtual int Execute();  // slot 1, 0x801A8880
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A8E68

private:
    bool mArrived;  // +0x08
    int mMoveTime;  // +0x0C
};

// Vtable 0x8077F700.
class ControlChaseFollow : public ControlBase {
public:
    ControlChaseFollow(CharaTask* owner);  // 0x801A90BC
    virtual int Execute();  // slot 1, 0x801A90E4
    virtual bool EnableControlMotion() { return true; }  // slot 13, 0x801AA95C

private:
    int mUnk08;  // +0x08, not set by the constructor, never used
};

}  // namespace chr

#endif  // CHR_CONTROL_CHASE_H
