#pragma once
#ifndef GS_BASELOCATION_H
#define GS_BASELOCATION_H

#include "atn/Vector3.h"

// Types of the scene files (/game_scene/*.gs), read by GameScene. The type names are from LastWorld_tools.rso, the
// names of the members are descriptive.
namespace gs {

// Head of every point, box and group of a scene, sizeof 0x10; GameScene::ReadLocation reads it from the file.
struct BaseLocation {
    const atn::Vector3& GetPosition() const { return mPosition; }

    int mId;                 // +0x00
    atn::Vector3 mPosition;  // +0x04
};

// Flag that a point needs, sizeof 0x10; read by GameScene::ReadPointCondition.
struct PointCondition {
    int Check() const;

    int mEnabled;  // +0x00, 0: the point does not need a flag
    int mType;     // +0x04, 1: GameTask::GetGlobalFlag, else GetLocalFlag
    int mFlagNo;   // +0x08
    int mValue;    // +0x0C, value that the flag must have
};

// Range of the chapter number (GameTask +0x10D0) that a point needs, sizeof 0xC; read by GameScene::ReadPointCondition.
struct PointConditionSub {
    int Check() const;

    int mEnabled;  // +0x00
    int mStart;    // +0x04
    int mEnd;      // +0x08
};

}  // namespace gs

#endif  // GS_BASELOCATION_H
