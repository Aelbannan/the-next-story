#pragma once
#ifndef CHR_CONTROL_CDN_H
#define CHR_CONTROL_CDN_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077DB68.
class ControlCdnStone : public ControlBase {
public:
    ControlCdnStone(CharaTask* owner, int noTimer);  // 0x8018EEC4
    virtual int Execute();  // slot 1, 0x8018F090
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8018F254

private:
    atn::Vector3 mOffset;  // +0x08, shown as mStoneOffset of the owner
    atn::Vector3 mShake;   // +0x14, x and z: direction of the shake, y: frames that are left of it
    int mTimer;            // +0x20, frames until the end; shaking the lever takes 14 off
    int mNoTimer;          // +0x24
};

// Vtable 0x8077DAF0.
class ControlCdnRestoreStone : public ControlBase {
public:
    ControlCdnRestoreStone(CharaTask* owner);  // inlined in ControlCdnStone::GetNextFunc
    virtual int Execute();  // slot 1, 0x8018F968
};

// Vtable 0x8077DA78.
class ControlCdnParalyzed : public ControlBase {
public:
    ControlCdnParalyzed(CharaTask* owner);  // 0x8018F970
    virtual int Execute();  // slot 1, 0x8018FAA4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8018FB0C
    virtual void Cancel();  // slot 5, 0x8018FAAC

private:
    int mUnk08;  // +0x08, not set by the constructor, never used
};

// Vtable 0x8077DA00.
class ControlCdnRestoreParalyzed : public ControlBase {
public:
    ControlCdnRestoreParalyzed(CharaTask* owner);  // 0x8018FEBC
    virtual int Execute();  // slot 1, 0x8018FF64
};

// Vtable 0x8077D988.
class ControlCdnBetray : public ControlBase {
public:
    ControlCdnBetray(CharaTask* owner, int team, int betrayKind);  // 0x8018FF6C
    virtual int Execute();  // slot 1, 0x80190150
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80190270
    virtual void Cancel();  // slot 5, 0x80190844

private:
    int mTeam;        // +0x08
    int mBetrayKind;  // +0x0C, 0: COND_SHADE, others: COND_CHARM
};

// Vtable 0x8077D910.
class ControlCdnSleep : public ControlBase {
public:
    ControlCdnSleep(CharaTask* owner);  // 0x801908F0
    virtual ~ControlCdnSleep();  // slot 0, 0x80190A2C
    virtual int Execute();  // slot 1, 0x80190AB0
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80190AB8

private:
    int mUnk08;  // +0x08, only set by the constructor
    int mUnk0C;  // +0x0C, only set by the constructor
};

// Vtable 0x8077D898.
class ControlCdnRestoreSleep : public ControlBase {
public:
    ControlCdnRestoreSleep(CharaTask* owner);  // 0x80190E80
    virtual int Execute();  // slot 1, 0x80190F40
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80190F90
};

// Vtable 0x8077D820.
class ControlCdnPiyo : public ControlBase {
public:
    ControlCdnPiyo(CharaTask* owner, const atn::Vector3& direction, int time, int isLong);  // 0x80191170
    virtual ~ControlCdnPiyo();  // slot 0, 0x801915B8
    virtual int Execute();  // slot 1, 0x8019163C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80191828

private:
    int mStep;                    // +0x08
    float mTimer;                 // +0x0C
    int mLong;                    // +0x10, the longer time of a skill with flag 0x200
    atn::Vector3 mPushDirection;  // +0x14
    atn::Vector3 mRotation;       // +0x20
};

// Vtable 0x8077D7A8.
class ControlCdnRestorePiyo : public ControlBase {
public:
    ControlCdnRestorePiyo(CharaTask* owner);  // 0x80191A44
    virtual int Execute();  // slot 1, 0x80191AF0
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80191B50
};

// Vtable 0x8077D730.
class ControlCdnPsycho : public ControlBase {
public:
    ControlCdnPsycho(CharaTask* owner, int isLong);  // 0x80191D30
    virtual ~ControlCdnPsycho();  // slot 0, 0x80191E38
    virtual int Execute();  // slot 1, 0x80191EA4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80191FF8

private:
    int mStep;     // +0x08, step: 0, 1
    float mTimer;  // +0x0C, timer, starts at 210
    int mIsLong;   // +0x10, only set by the constructor
};

// Vtable 0x8077D6B8.
class ControlCdnRestorePsycho : public ControlBase {
public:
    ControlCdnRestorePsycho(CharaTask* owner);  // 0x80192130
    virtual int Execute();  // slot 1, 0x80192190
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80192198
};

}  // namespace chr

#endif  // CHR_CONTROL_CDN_H
