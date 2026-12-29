#pragma once
#ifndef EM316LASTLASER_H
#define EM316LASTLASER_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// Trail that the laser leaves on the ground: a list of lines, each with one effect. sizeof 0x3C, vtable 0x807889C0.
// The class name is in the RTTI; all other names are descriptive.
class LaserTrace {
public:
    // sizeof 0x50 (operator new before 0x8031E0E4).
    struct Line {
        atn::Matrix3x4 mMatrix;   // +0x00, from the end of the line, scaled with its length
        atn::Vector3 mStart;      // +0x30
        atn::Vector3 mDirection;  // +0x3C
        float mLength;            // +0x48
        int mLife;                // +0x4C, frames
    };

    LaserTrace();           // 0x8031D4F4
    virtual ~LaserTrace();  // slot 0 0x8031D57C

    void Clear();
    void Update();
    // 0x8031D6DC, name descriptive: starts a trail
    void Start(const atn::Vector3& position, const atn::Vector3& normal);
    // 0x8031E078, name descriptive: adds a line
    void AddLine(const atn::Vector3& position);
    // 0x8031E8BC, name descriptive: moves the end of the trail
    void MoveEnd(const atn::Vector3& position, const atn::Vector3& normal);

    int mActive;                      // +0x04, 0x8031D520
    const atn::EffFile* mLineEffect;  // +0x08, 0x8031B97C
    const atn::EffFile* mEndEffect;   // +0x0C, 0x8031B980
    atn::Vector3 mPosition;           // +0x10, 0x8031D528
    atn::Vector3 mNormal;             // +0x1C, 0x8031D534
    std::vector<Line*> mLines;        // +0x28, 0x8031D540
    Line* mLastLine;                  // +0x34, 0x8031D54C
    atn::SoundHandle mSound;          // +0x38, constructed at 0x8031D554
};

// sizeof 0x15D0 (operator new before 0x805A5E94). Constructor 0x8031B0A8, destructor 0x8031B3CC, vtable 0x80788890.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em316LastLaser : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    // ACTION_MODE_CHARGE is never set, the laser starts at once.
    enum { ACTION_MODE_APPEAR = 6, ACTION_MODE_CHARGE = 7, ACTION_MODE_LASER = 8, ACTION_MODE_LASER_END = 9 };

    Em316LastLaser(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em316LastLaser();                            // slot 0  0x8031B3CC
    virtual bool Query();                                 // slot 1  0x8031B6E0
    virtual void Execute();                               // slot 2  0x8031B9B4
    virtual void Draw();                                  // slot 3  0x8031C530
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8031C534
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8031C584
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x8031C754
    virtual void ControlDead();                           // slot 57 0x8031C894

    // The names are descriptive.
    void UpdateLaser();  // 0x8031CA30, name descriptive: ACTION_MODE_LASER: the laser moves along mLaserMoveDirection
    void ClearCounter();  // 0x8031D27C, name descriptive: clears the counters and gets a new hit id
    void StartDefaultMode();  // 0x8031D2BC, name descriptive: back to ACTION_MODE_NORMAL
    void StartLaser();   // 0x8031D350, name descriptive: starts ACTION_MODE_LASER
    atn::Vector3 GetNodePosition(CharaTask* chara, const char* nodeName);
    float GetDistance(CharaTask* chara, const char* nodeName);
    void UpdateColliCapsule();
    void Appear(const atn::Vector3& position, const atn::Vector3& offset);  // ACTION_MODE_APPEAR
    void StartFall();                                           // ACTION_MODE_DEAD, after the death
    void EndLaser();                                            // ACTION_MODE_LASER_END
    PlayerTask* GetNearestPlayer() const;
    void TurnTo(CharaTask* chara);
    void TurnToTarget();

    atn::LH_Binary mParamFile;          // +0x14B0, constructed at 0x8031B0E0
    CharaTask* mTarget;                 // +0x14B8, 0x8031B0E8
    int mUnk14BC;                       // +0x14BC, 0x8031B0F0, only cleared
    int mActionTimer;                   // +0x14C0, 0x8031B0F4
    int mUnk14C4;                       // +0x14C4, 0x8031B0F8, only set by the constructor
    atn::Vector3 mHomePosition;         // +0x14C8, constructed at 0x8031B0FC
    atn::Vector3 mAppearStartPosition;  // +0x14D4, constructed at 0x8031B110, never read
    atn::Vector3 mAppearPosition;       // +0x14E0, constructed at 0x8031B124, as in Em316LaserSphere; never read
    float mAppearMoveRate;              // +0x14EC, debug label "AppearMoveRate"
    atn::Vector3 mFallMove;             // +0x14F0, constructed at 0x8031B134
    float mFallAcceleration;            // +0x14FC, 0x8031C6AC
    atn::Vector3 mLaserDirection;       // +0x1500, constructed at 0x8031B148
    atn::Vector3 mLaserTargetPosition;  // +0x150C, constructed at 0x8031B15C
    atn::Vector3 mUnk1518;              // +0x1518, constructed at 0x8031B170, only set by the constructor
    atn::Vector3 mLaserMoveDirection;   // +0x1524, constructed at 0x8031B178
    int mAttackWaitTimer;               // +0x1530, 0x8031B180
    const db::Skill* mLaser;            // +0x1534, 0x8031B920
    LaserTrace mLaserTrace;             // +0x1538, constructed at 0x8031B188
    atn::EffFile mSk043f01Eff;          // +0x1574, constructed at 0x8031B190
    atn::EffFile mSk043c01Eff;          // +0x1580, constructed at 0x8031B198
    atn::EfpFile mSk043aEfp;            // +0x158C, constructed at 0x8031B1A0
    atn::EfpFile mSk043dEfp;            // +0x1598, constructed at 0x8031B1A8
    atn::EfpFile mSk043eEfp;            // +0x15A4, constructed at 0x8031B1B0
    atn::EfpFile mUc066Efp;             // +0x15B0, constructed at 0x8031B1B8
    atn::MindowsScopePtr mMindows;      // +0x15BC, constructed at 0x8031B1C0
    int mDebugDisp;                     // +0x15C0, debug label "DebugDisp"
    int mDebugLog;                      // +0x15C4, debug label "DebugLog"
    int mUnk15C8;                       // +0x15C8, 0x8031B1DC, only set by the constructor
    int mUnk15CC;                       // +0x15CC, 0x8031B1E0, only set by the constructor
};

#endif  // EM316LASTLASER_H
