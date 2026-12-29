#pragma once
#ifndef STEERVEHICLE_H
#define STEERVEHICLE_H

#include "CharaPointMove.h"
#include "CharaTask.h"
#include "atn/Vector3.h"

// The way of a character, sizeof 0x90 (0x80135FF4). It is written but never read: the steering is switched off, both
// functions that would use it are empty, and only mEnabled of Config::SteeringConfig is read. The name is in
// LastWorld_tools.rso: its debug symbols have the type behind CharaTask::BufferedSkill and before the type of
// CharaTask::mPathPoints, and mSteerVehicle is the only member there that points to a class of its own. The names of the
// members are descriptive.
class SteerVehicle {
public:
    explicit SteerVehicle(CharaTask* owner);  // 0x80135284
    ~SteerVehicle();                          // 0x801352F8

    // 0x80135338, name descriptive: copies its arguments
    void SetPath(const Path& path, const atn::Vector3& direction);
    void fn_8013537C();                                              // 0x8013537C, empty; ControlAction calls it first
    void fn_80135380();                                              // 0x80135380, empty; for CHARA_FLAG_NEAR

    CharaTask* mOwner;                 // +0x00
    Path mPath;                        // +0x04
    atn::Vector3 mDirection;           // +0x24
    atn::Vector3 mUnk30;               // +0x30, not set, never used
    float mUnk3C;                      // +0x3C, only set by the constructor
    int mUnk40;                        // +0x40, only set by the constructor
    int mUnk44;                        // +0x44, only set by the constructor
    unsigned char mUnk48[0xC];         // +0x48, not set, never used
    atn::Vector3 mUnk54[5];            // +0x54, never read
};

#endif  // STEERVEHICLE_H
