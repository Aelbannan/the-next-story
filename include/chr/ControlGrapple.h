#pragma once
#ifndef CHR_CONTROL_GRAPPLE_H
#define CHR_CONTROL_GRAPPLE_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80780DE8.
class ControlJumpAt : public ControlBase {
public:
    ControlJumpAt(CharaTask* owner, const atn::Vector3& position, CharaTask* target);  // 0x801B529C
    virtual int Execute();  // slot 1, 0x801B5370
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801B54E8

private:
    atn::Vector3 mStartPosition;  // +0x08
    CharaTask* mTarget;           // +0x14
};

// Vtable 0x80780D70.
class ControlGrapple : public ControlBase {
public:
    // Only inlined in the game.
    ControlGrapple(CharaTask* owner, CharaTask* heldChara) : ControlBase(owner), mHeldChara(heldChara) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GRAPPLE);
        mOwner->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_SK03C, 0.0f, 1, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801B5894
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801B5A2C

private:
    CharaTask* mHeldChara;  // +0x08, whom it holds
};

// Vtable 0x80780CF8.
class ControlGrappled : public ControlBase {
public:
    ControlGrappled(CharaTask* owner, CharaTask* holder);  // 0x801B618C
    virtual int Execute();  // slot 1, 0x801B6278
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801B6494

private:
    CharaTask* mHolder;   // +0x08, who holds it
    int mRestSwingCount;  // +0x0C, how often the stick has to be moved to get free, starts with 60
};

// Vtable 0x80780C80.
class ControlGrappleThrown : public ControlBase {
public:
    // Only inlined in the game.
    ControlGrappleThrown(CharaTask* owner, CharaTask* thrower) : ControlBase(owner), mThrower(thrower) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_GRAPPLE_THROWN);
        atn::Model* model = mOwner->GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_SK03D, 0.0f, 0, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801B6E70

private:
    CharaTask* mThrower;  // +0x08, who throws it off, only set by the constructor
};

// Vtable 0x80780C08.
class ControlGrappledThrow : public ControlBase {
public:
    ControlGrappledThrow(CharaTask* owner, CharaTask* holder);  // 0x801B7184
    virtual int Execute();  // slot 1, 0x801B7218

private:
    CharaTask* mHolder;  // +0x08, whom it throws off, only set by the constructor
};

}  // namespace chr

#endif  // CHR_CONTROL_GRAPPLE_H
