#pragma once
#ifndef EM305VAMPIRE_H
#define EM305VAMPIRE_H

#include "SpecialEnemyBase.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1608 (operator new before 0x805A55D8). Constructor 0x802E8580, destructor 0x802E89B0, vtable 0x807873E8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em305Vampire : public SpecialEnemyBase {
public:
    // Values of mXxxState. Names descriptive, from the parameters mSpdUpWait and mSpdUpTime.
    enum { XXX_STATE_NONE = 0, XXX_STATE_WAIT = 1, XXX_STATE_SPEED_UP = 2 };
    // Values of mWeakenType. Names after the parameters of each type (mSpeed1st and so on).
    enum { WEAKEN_NONE = 0, WEAKEN_1ST = 1, WEAKEN_2ND = 2, WEAKEN_3RD = 3 };
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_SHINE = 6,     // mShineSkill
        ACTION_MODE_TACKLE = 7,
        ACTION_MODE_DOOR = 8,
        ACTION_MODE_WEAKEN = 13,
        ACTION_MODE_ROLLING = 14,  // mRollingSkill, ends the weakening
        ACTION_MODE_STUN = 15      // for mStunTime
    };

    // Door between two points of the scene, from the "door_route" lines of the data file. The names are descriptive.
    struct DoorRoute {
        int mPointA;     // +0x00
        int mPointB;     // +0x04
        int mGimmickId;  // +0x08
        int mGimmickNo;  // +0x0C
    };

    Em305Vampire(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em305Vampire();                        // slot 0  0x802E89B0
    virtual bool Query();                           // slot 1  0x802E8B88
    virtual void Execute();                         // slot 2  0x802E9590
    virtual void Draw();                            // slot 3  0x802E9D38
    virtual void UpdateCollision();                 // slot 6  0x802EA27C
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x802E9DEC
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802E9FC8
    virtual void ControlDead();                     // slot 57 0x802EB9F8
    virtual void StartIdle() {}                     // slot 61 0x802EC66C
    virtual void SetActionMode(int mode) {}         // slot 62 0x802EC668
    virtual void UpdateActionMode() {}              // slot 63 0x802EC664
    virtual void UpdateAction() {}                  // slot 64 0x802EC660
    virtual void SelectAction();                    // slot 69 0x802EA994, new, name descriptive

    // The names are descriptive. The mode is mActionMode.
    void UpdateMove();  // 0x802EA490, name descriptive: moves along the route or towards the target
    void UpdateNormal();  // 0x802EABE4, name descriptive: updates the movement without an attack
    void UpdateShine();  // 0x802EAC70, name descriptive: ACTION_MODE_SHINE
    void UpdateTackle();  // 0x802EAF68, name descriptive: ACTION_MODE_TACKLE
    void UpdateDoor();  // 0x802EB1F4, name descriptive: ACTION_MODE_DOOR, goes through a door
    void UpdateWeaken();  // 0x802EB61C, name descriptive: ACTION_MODE_WEAKEN, gets mWeakenType by the HP left
    unsigned int GetNearestWeakenRoute() const;  // inlined in Em305Vampire::UpdateWeaken
    void UpdateRolling();  // 0x802EB814, name descriptive: ACTION_MODE_ROLLING
    void UpdateStun();    // 0x802EB97C, name descriptive: ACTION_MODE_STUN
    void StartNormal();  // 0x802EBABC, name descriptive: starts ACTION_MODE_NORMAL
    void StartShine();   // 0x802EBB14, name descriptive: starts ACTION_MODE_SHINE
    void StartTackle();  // 0x802EBBA8, name descriptive: starts ACTION_MODE_TACKLE
    void StartWeaken();  // 0x802EBF40, name descriptive: starts ACTION_MODE_WEAKEN
    void StartRolling();  // 0x802EC098, name descriptive: starts ACTION_MODE_ROLLING
    void StartStun();    // 0x802EC160, name descriptive: starts ACTION_MODE_STUN
    void StartDeath();   // 0x802EC280, name descriptive: starts ACTION_MODE_DEAD
    void CreateMindows();  // 0x802EC38C, name descriptive: adds the debug folder

    // Inlined in Em305Vampire::UpdateMove; the names are descriptive.
    const DoorRoute* FindDoorRoute(int pointA, int pointB);
    void StartDoor(const atn::Vector3& position, const DoorRoute* route);  // starts ACTION_MODE_DOOR

    atn::LH_Binary mParamFile;       // +0x14D4, constructed at 0x802E85B4
    std::vector<DoorRoute> mDoorRoutes;                 // +0x14DC, destroyed at 0x802E8B38
    std::vector<const gs::WarpPoint*> mWeakenRoute;  // +0x14E8, "weaken_route" lines, destroyed at 0x802E8B0C
    CharaTask* mTarget;               // +0x14F4, 0x802E95C8
    int mActionState;                 // +0x14F8, 0x802E85EC
    int mActionTimer;                 // +0x14FC, 0x802E85F0
    int mWeakened;                    // +0x1500, 0x802E85F4
    int mBlockedHitCount;             // +0x1504, 0x802E85F8: hits without damage
    int mUnk1508;                     // +0x1508, 0x802E85FC, only set by the constructor
    const db::Skill* mTackleSkill;    // +0x150C, 0x802E8600
    const db::Skill* mShineSkill;     // +0x1510, 0x802E8604
    const db::Skill* mRollingSkill;   // +0x1514, 0x802E8608
    atn::Vector3 mTackleMove;         // +0x1518, 0x802EBC8C
    int mWeakenTimer;                 // +0x1524, 0x802E860C
    int mWeakenType;                  // +0x1528, debug label "WeakenType"
    float mXxxSpeed;                  // +0x152C, debug label "xxxSpeed"
    int mXxxState;                    // +0x1530, debug label "xxxState"
    int mXxxTime;                     // +0x1534, debug label "xxxTime"
    float mWeakenSpeedRate;           // +0x1538, 0x802E8620
    int mSilverArrowHit;              // +0x153C, 0x802E8624: a silver arrow hit it once
    int mSilverArrowHitCount;         // +0x1540, 0x802E8628
    atn::Vector3 mMoveStart;          // +0x1544, 0x802EA670
    atn::Vector3 mMoveEnd;            // +0x1550, 0x802EA680
    const DoorRoute* mDoorRoute;      // +0x155C, door of ACTION_MODE_DOOR (0x802EA688)
    int mWeakenRouteIndex;            // +0x1560, 0x802E8648
    atn::EfpFile mUc031Efp;           // +0x1564, constructed at 0x802E864C
    atn::EfpFile mUc007Efp;           // +0x1570, constructed at 0x802E8654
    atn::EfpFile mSk021aEfp;          // +0x157C, constructed at 0x802E865C
    atn::EfpFile mSk025Efp;           // +0x1588, constructed at 0x802E8664
    atn::EfpFile mSc00301cEfp;        // +0x1594, constructed at 0x802E866C
    atn::SoundHandle mSoundEm305001;  // +0x15A0, constructed at 0x802E8674
    atn::SoundHandle mSoundEm305002;  // +0x15A4, constructed at 0x802E867C
    int mNormalWaitTime;              // +0x15A8, 0x802E9420
    int mThroughWaitTime;             // +0x15AC, 0x802E9448
    unsigned char mUnk15B0[0x8];      // +0x15B0, never used
    int mStunTime;                    // +0x15B8, 0x802E86BC
    atn::MindowsScopePtr mMindows;    // +0x15BC, destroyed at 0x802E8A24
    int mDebugDisp;                   // +0x15C0, debug label "DebugDisp"
    atn::Color mWeakenColor;          // +0x15C4, debug label "WeakenColor"
    float mNormalSpeedRate;           // +0x15D4, 0x802E86D8
    float mSpeed1st;                  // +0x15D8, debug label "Speed1st"
    float mSpeed2nd;                  // +0x15DC, debug label "Speed2nd"
    float mSpeed3rd;                  // +0x15E0, debug label "Speed3rd"
    int mTime1st;                     // +0x15E4, debug label "Time1st"
    int mTime2nd;                     // +0x15E8, debug label "Time2nd"
    int mTime3rd;                     // +0x15EC, debug label "Time3rd"
    float mWeaken1to2;                // +0x15F0, debug label "1stTo2nd"
    float mWeaken2to3;                // +0x15F4, debug label "2ndTo3rd"
    float mSpdUpRate;                 // +0x15F8, debug label "SpdUpRate"
    int mSpdUpTime;                   // +0x15FC, debug label "SpdUpTime"
    int mSpdUpWait;                   // +0x1600, debug label "SpdUpWait"
    int mSilverArrowCount;            // +0x1604, 0x802E86F4
};

#endif  // EM305VAMPIRE_H
