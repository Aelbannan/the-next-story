#pragma once
#ifndef CHR_CONTROL_BASE_H
#define CHR_CONTROL_BASE_H

#include "CharaTask.h"
#include "atn/MathConstant.h"
#include "atn/Vector3.h"
#include "boost/function.h"

namespace chr {

// Base of every chr::Control* class: one action that has taken over a CharaTask, which owns it
// through CharaTask::mControl. Vtable 0x8077DC90 (22 slots); slot 1 is pure.

class ControlBase {
public:
    ControlBase(CharaTask* owner) : mOwner(owner) {}
    virtual ~ControlBase() {}                       // slot 0
    // The names of the slots are descriptive, slots 15 and 16 are not understood.
    virtual int Execute() = 0;                      // slot 1, per-frame update; non-zero when finished
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80192758: what the owner does next
    virtual atn::Vector3 GetPosition() const;             // slot 3, 0x80192578: the owner's position
    virtual atn::Vector3 GetDirection() const;            // slot 4, 0x80192590: the owner's direction; the charge and
                                                          // the wall slash return their goal here
    virtual void Cancel() {}                        // slot 5, 0x800E70A8
    virtual float GetHitEndFrame() { return 0.0f; }  // slot 6, 0x80158C9C
    virtual int IsHitFrame() { return false; }     // slot 7, 0x80158D58
    virtual int IsAttackingFrame() const { return false; }  // slot 8, 0x80158E14
    virtual int GetHitNum() { return 1; }           // slot 9, 0x800FCD1C
    virtual int GetHitIndex() { return 0; }         // slot 10, 0x800E60FC
    virtual int GetHitEffectNo() { return 0; }      // slot 11, 0x8017A220
    virtual int GetDamageMotionNo(int) { return -1; }  // slot 12, 0x8017A2F8
    virtual bool EnableControlMotion() { return false; }  // slot 13, 0x801446E8
    virtual void UpdateMotionCallback() {}          // slot 14, 0x80147A0C
    virtual int VFunc15() { return false; }        // slot 15, 0x80188088
    virtual int VFunc16() { return 0; }             // slot 16, 0x80188080
    // slot 17, 0x80188064, name descriptive
    virtual atn::Vector3 GetTargetPosition() const { return atn::constant::VEC3_ZERO; }
    virtual bool IsAboutToAttack() const { return false; }  // slot 18, 0x800EE5A4
    virtual int IsHitDone() { return 0; }           // slot 19, 0x80151180
    virtual bool IsCameraCursor() { return false; }  // slot 20, 0x80147A10
    virtual void StopSound() {}                     // slot 21, 0x80188060

protected:
    CharaTask* mOwner;  // +0x04
};

}  // namespace chr

#endif  // CHR_CONTROL_BASE_H
