#pragma once
#ifndef CHR_CONTROL_WALL_H
#define CHR_CONTROL_WALL_H

#include <math.h>

#include "atn/MatrixUtil.h"
#include "chr/ControlMoveCursor.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80782408.
class ControlWallUp : public ControlMoveCursor {
public:
    ControlWallUp(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& direction);  // 0x801C9F6C
    virtual int Execute();  // slot 1, 0x801CA1E0
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801CAAF0
    virtual void Cancel();   // slot 5, 0x801CB2BC
    virtual void UpdateMotionCallback();  // slot 14, 0x801CB24C

    void SetCanceled(bool canceled) { mCanceled = canceled; }  // inlined in 0x80374CE0, the name is descriptive
    void SetSlashTarget(CharaTask* target) { mSlashTarget = target; }  // 0x803D6FD4, weak

private:
    atn::Vector3 mWallPosition;  // +0x28
    atn::Vector3 mDirection;     // +0x34
    float mMoveTimer;            // +0x40
    float mTimer;                // +0x44
    float mStartHeight;          // +0x48
    bool mSlashNext;             // +0x4C
    bool mUnk4D;                 // +0x4D, cleared by the charge button; nothing sets it
    bool mCanceled;              // +0x4E
    CharaTask* mSlashTarget;     // +0x50, the enemy that the wall slash hits
};

// Vtable 0x80782390.
class ControlWallDown : public ControlBase {
public:
    // Only inlined in the game.
    ControlWallDown(CharaTask* owner, const atn::Vector3& goal) : ControlBase(owner), mGoalPosition(goal) {
        mOwner->SetCtrlModeSub(CharaTask::CTRL_SUB_WALL_DOWN);
        mStartPosition = mOwner->GetPosition();
        atn::Model* model = mOwner->GetModel();
        atn::Vector3 rotation(mOwner->GetRotation());
        rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
        mOwner->SetRotation(rotation);
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, MOTION_ID::CH_IMS06C, 0.4f, 0, 0, 0.1f, 1);
        model->SetMotionSpeed(0, 1.0f);
    }
    virtual int Execute();  // slot 1, 0x801CB2D4
    virtual void Cancel();  // slot 5, 0x801CB41C

private:
    atn::Vector3 mStartPosition;  // +0x08, position of the owner at the start
    atn::Vector3 mGoalPosition;   // +0x14
};

// Vtable 0x80782318.
class ControlWallSlash : public ControlBase {
public:
    ControlWallSlash(CharaTask* owner, const atn::Vector3& target, const atn::Vector3* returnPosition);  // 0x801CB434
    virtual int Execute();  // slot 1, 0x801CB76C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801CBB34
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801CBAD8
    virtual atn::Vector3 GetDirection() const;  // slot 4, 0x801CBAAC
    virtual void Cancel();  // slot 5, 0x801CBAEC
    virtual int IsAttackingFrame() const;  // slot 8, 0x801CBAC0
    virtual int IsHitDone();  // slot 19, 0x801CBFE4

private:
    // inlined, the name is descriptive
    void Hit(const db::Skill* skill, const atn::Vector3& position, const atn::Vector3& rotation);

    atn::Vector3 mPosition;        // +0x08, given to the camera by GetPosition, lower than the owner
    atn::Vector3 mTargetPosition;  // +0x14
    atn::Vector3 mStartPosition;   // +0x20, position of the owner at the start
    float mTimer;                  // +0x2C
    int mHitDone;                  // +0x30
    int mHasReturnPosition;        // +0x34, 1 if mReturnPosition is set
    atn::Vector3 mReturnPosition;  // +0x38
};

}  // namespace chr

#endif  // CHR_CONTROL_WALL_H
