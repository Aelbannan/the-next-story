#pragma once
#ifndef CHR_CONTROL_GMK_H
#define CHR_CONTROL_GMK_H

#include "chr/ControlBase.h"

class GimmickCommon;
class Np131LivingArmor;

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80780B10.
class ControlGmkCoffinOpening : public ControlBase {
public:
    ControlGmkCoffinOpening(CharaTask* owner, const atn::Vector3& position, float angle);  // 0x801B409C
    virtual int Execute();  // slot 1, 0x801B417C

private:
    int mStep;  // +0x08
};

// Vtable 0x80780A98.
class ControlGmkCoffinOpen : public ControlBase {
public:
    ControlGmkCoffinOpen(CharaTask* owner, const atn::Vector3& position, float angle, int hasEnemy);  // 0x801B4238
    virtual int Execute();  // slot 1, 0x801B4344
};

// Vtable 0x80780A20.
class ControlGmkCoffinGetUp : public ControlBase {
public:
    ControlGmkCoffinGetUp(CharaTask* owner, const atn::Vector3& position, const atn::Vector3& rotation);  // 0x801B4394
    virtual int Execute();  // slot 1, 0x801B44E8

private:
    int mTimer;  // +0x08, timer, starts at 60
    int mStep;   // +0x0C
};

// Vtable 0x807809A8.
class ControlGmkTrapBat : public ControlBase {
public:
    ControlGmkTrapBat(CharaTask* owner, float damage);  // 0x801B46E8
    virtual int Execute();  // slot 1, 0x801B4788
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801B47EC

private:
    float mDamage;  // +0x08, HP lost per update
};

// Vtable 0x80780930.
class ControlGmkBreakArmor : public ControlBase {
public:
    ControlGmkBreakArmor(CharaTask* owner, GimmickCommon* gimmick, Np131LivingArmor* armor);  // 0x801B4D34
    virtual int Execute();  // slot 1, 0x801B507C

private:
    GimmickCommon* mGimmick;    // +0x08
    Np131LivingArmor* mArmor;  // +0x0C, type inferred from the callee 0x8054770C
};

}  // namespace chr

#endif  // CHR_CONTROL_GMK_H
