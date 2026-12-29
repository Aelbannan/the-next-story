#pragma once
#ifndef CHARAPOINTMOVE_H
#define CHARAPOINTMOVE_H

#include "atn/ColliBase.h"
#include "atn/Vector3.h"

class CharaTask;

// Straight piece of the way, between two points of GameScene::mMovePointList (0x80129670). sizeof 0x20.
// The name is in LastWorld_tools.rso, whose debug symbols have Path and atn::Line directly behind CharaPointMove; the
// size of the record fits a line and two more members.
struct Path {
    atn::Line mLine;     // +0x00, from the start to the end, the direction is not normalized
    float mStartRadius;  // +0x18
    float mEndRadius;    // +0x1C
};

// sizeof 0xA8, constructor 0x80125320, which calls the reset at 0x8012539C.
// CharaTask holds one at +0x1030 and CharaAIData one at +0x0C.
// 0x80126214 and the other methods get its address in r3 (0x801399B8).
// The class name is in LastWorld_tools.rso; it is matched to this layout by the
// "invalid pointmove" messages of the CharaTask functions that drive it (0x8016F824).
// The names of the members are descriptive, unless a comment says something else.
class CharaPointMove {
public:
    // Values of mHideSide, CharaTask::mHideSide and CharaTask::FindHideSide. Names descriptive, after
    // GameScene::HideWall::FLAG_.
    enum {
        HIDE_SIDE_NONE = 0,
        HIDE_SIDE_START = 1,  // at the first point of the wall
        HIDE_SIDE_END = 2,    // at the second one
        HIDE_SIDE_OVER = 3    // looks over it
    };
    // Bits of mFlags. Names descriptive.
    enum {
        FLAG_KEEP = 1,                  // StopUnlessKept does not stop it
        FLAG_EXACT_POINT = 2,           // goes to the points themselves, not to a random place near them
        FLAG_NOT_STRAIGHT = 4,          // CanGoStraight is never true
        FLAG_ANY_ROTATION = 8,          // ends without the turn at the destination
        FLAG_BESIDE_WAY = 0x10,         // the random place lies beside the way
        FLAG_NO_STUCK_TEST = 0x20,      // does not start again if it does not get on
        FLAG_BEGIN_WITH_POINTS = 0x40,  // Start does not test the straight way
        FLAG_NO_PUSH = 0x80             // pushes nobody with gs::NpcSetPoint::FLAG_NO_PUSH
    };
    // Values of mMoveKind and mDestKind: what the character walks to. Names descriptive, from what each value does.
    enum {
        MOVE_NONE = -1,
        MOVE_POINT = 0,            // the next point on the way
        MOVE_HIDE_POINT = 1,
        MOVE_HIDE_SIDE = 2,        // along the wall to the side of the hide point
        MOVE_WARP_POINT = 3,
        MOVE_TARGET = 4,
        MOVE_POSITION = 5,
        MOVE_TARGET_DISTANCE = 6,  // keeps a distance to the target
        MOVE_TARGET_ANGLE = 7      // a place at an angle of the target
    };
    CharaPointMove();

    void Reset();                // 0x8012539C, name descriptive: back to no destination
    bool IsValid() const;        // 0x80125474, name descriptive: is the destination usable
    int Start();                 // 0x801255C8, name descriptive: starts the way to the destination that was set
    void Update();               // 0x80126214, name descriptive: per-frame update
    // 0x80127D8C, name descriptive: stops; the arguments go to CharaTask::ResetControl
    void Stop(int keepHide, int keepGuard, int keepChant);
    float GetDistance() const;   // 0x801279E8, name descriptive: distance to the destination
    bool StopUnlessKept();       // 0x80127EF4, name descriptive: stops unless bit 0 of mFlags is set
    void Restart();              // 0x80128090, name descriptive: sets the same destination again
    // Each sets a destination. position is the present position, flags goes to mFlags.
    // 0x80128508, name descriptive: point of GameScene::mMovePointList, from 1
    void SetPoint(int no, const atn::Vector3& position, int flags);
    // 0x801286F0, name descriptive: point of GameScene::mHidePointList, from 1
    void SetHidePoint(int no, const atn::Vector3& position, int flags);
    // 0x80128818, name descriptive: gs::WarpPoint by id
    void SetWarpPoint(int id, const atn::Vector3& position, int flags);
    void SetTarget(CharaTask* target, const atn::Vector3& position, int flags);  // 0x80128930, name descriptive
    // 0x80128A30, name descriptive
    void SetPosition(const atn::Vector3& target, const atn::Vector3& position, float rotationY, int flags);
    // 0x80128B20, name descriptive
    void SetTargetDistance(CharaTask* target, const atn::Vector3& position, float distance, int flags);
    // 0x80128C08, name descriptive
    void SetTargetAngle(CharaTask* target, const atn::Vector3& position, float offsetAngle, int flags);
    // 0x80128CF8, name descriptive: can the owner walk to the destination in a straight line
    bool CanGoStraight() const;
    void GoToDestination();      // 0x80129144, name descriptive: leaves the points and goes to the destination itself
    Path FindPath(int start, int end);        // 0x80129670, name descriptive: between two points, from 1

    // Position of the point no for the owner. Inlined at every use; the name is descriptive.
    atn::Vector3 GetPointPosition(int no) const;

    // Inlined at every use, like CharaTask::CheckFlag; the name is descriptive.
    bool HasFlag(unsigned int mask) const { return (mFlags & mask) == mask; }

    // Weak functions in the game, the names are descriptive.
    int IsStopped() const { return mIsStopped; }                       // 0x8013C3F4
    int GetUsePoints() const { return mUsePoints; }                    // 0x8013C424
    const atn::Vector3& GetMoveVector() const { return mMoveVector; }  // 0x80139F58
    const Path& GetPath() const { return mPath; }                      // 0x8013C3FC
    int GetMovePointType() const { return mMovePointType; }  // inlined in 0x801B0ED0, name is descriptive
    void SetMovePointType(int type) { mMovePointType = type; }  // 0x800EC24C, value of "movePointType="

    int mNow;                      // +0x00
    int mNext;                     // +0x04
    int mDest;                     // +0x08
    int mHide;                     // +0x0C
    atn::Vector3 mHidePosition;    // +0x10, place behind the wall
    int mHideSide;                 // +0x1C, HIDE_SIDE_
    int mWarpPointId;              // +0x20, number of a WarpPoint as goal
    CharaTask* mTarget;            // +0x24, its position is read
    float mGoalDistance;           // +0x28, the goal is reached inside this distance
    int mIsStopped;                // +0x2C, initially 1
    atn::Vector3 mTargetPosition;  // +0x30
    float mTargetRotationY;        // +0x3C
    int mMoveKind;                 // +0x40, what it walks to now
    int mDestKind;                 // +0x44, kind of the destination
    unsigned int mFlags;           // +0x48, bit flags
    atn::Vector3 mNextPosition;    // +0x4C, place that it walks to now
    atn::Vector3 mMoveVector;      // +0x58, way of the present frame
    atn::Vector3 mLastPosition;    // +0x64, position at the last update
    Path mPath;                    // +0x70, present piece of the way, initially with the direction (0, 0, 1)
    int mHideMoveFrame;            // +0x90, frames on the way to the wall
    int mUsePoints;                // +0x94, uses the MovePoints
    int mStuckFrame;               // +0x98, frames without a movement
    float mTargetOffsetAngle;      // +0x9C, angle of the place around the target
    int mMovePointType;            // +0xA0
    CharaTask* mOwner;             // +0xA4
};

#endif  // CHARAPOINTMOVE_H
