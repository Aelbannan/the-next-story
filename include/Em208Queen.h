#pragma once
#ifndef EM208QUEEN_H
#define EM208QUEEN_H

#include "EnemyTask.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace atn {
class D2A_Task;
}  // namespace atn

class GimmickCommon;

// sizeof 0x1558 (operator new before 0x805A5848). Constructor 0x802C7BE4, destructor 0x802C7CBC, vtable 0x80786860.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em208Queen : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6,
        ACTION_MODE_JUMP = 7, ACTION_MODE_ROAR = 8, ACTION_MODE_CATCH = 9, ACTION_MODE_EAT = 10,
        ACTION_MODE_SWALLOW = 11, ACTION_MODE_SPIT_OUT = 12, ACTION_MODE_BITE = 13, ACTION_MODE_DOWN = 14,
        ACTION_MODE_TACKLE = 15
    };

    Em208Queen(atn::Task* parent, int charaId);

    virtual ~Em208Queen();                                // slot 0  0x802C7CBC
    virtual bool Query();                                 // slot 1  0x802C7D3C
    virtual void Execute();                               // slot 2  0x802C7F10
    virtual void Draw();                                  // slot 3  0x802C85B0
    virtual void UpdateCollision();                       // slot 6  0x802C9388
    virtual void ControlMotion();                         // slot 7  0x802C9750
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802C881C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802C8930
    virtual void InitDamageSphere();                      // slot 18 0x802C8A68
    virtual void UpdateDamageSphere();                    // slot 19 0x802C92D4
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802CCAAC
    virtual void ControlDead();                           // slot 57 0x802CC0F4

    void UpdateMove();                                 // 0x802C9880, name descriptive, moves
    void SelectAttack();                               // 0x802C9BF8, name descriptive, chooses an attack
    void UpdateJump();                                 // 0x802CA490, name descriptive, ACTION_MODE_JUMP
    void UpdateCatch();                                // 0x802CA8C0, name descriptive, ACTION_MODE_CATCH
    void UpdateSwallow();  // 0x802CAFB8, name descriptive, ACTION_MODE_SWALLOW, swallows an enemy
    void UpdateSpitOut();                              // 0x802CB1CC, name descriptive, ACTION_MODE_SPIT_OUT
    void UpdateBite();                                 // 0x802CB43C, name descriptive, ACTION_MODE_BITE, bites
    void UpdateDown();                                 // 0x802CB74C, name descriptive, ACTION_MODE_DOWN
    void UpdateTackle();                               // 0x802CB8A0, name descriptive, ACTION_MODE_TACKLE
    void StartJump(int fixed, atn::Vector3 position);  // 0x802CC19C, name descriptive, starts ACTION_MODE_JUMP
    void StartDown();                                  // 0x802CC39C, name descriptive, starts ACTION_MODE_DOWN
    void StartTackle(int next, CharaTask* target);     // 0x802CC4C8, name descriptive, starts ACTION_MODE_TACKLE
    void StartDeath();                                 // 0x802CC708, name descriptive, dies
    // 0x802CC834, name descriptive: damages the fragile objects around
    void DamageGimmicks(atn::Vector3 position, int damage, float distance, float angle);
    bool IsEating() const;  // 0x802CCA0C, name descriptive

    CharaTask* mTarget;             // +0x14B0
    CharaTask* mPrevTarget;         // +0x14B4, target of the frame before
    int mActionState;               // +0x14B8, step of the action
    int mActionTimer;               // +0x14BC, frames since the start of the action
    int mHungry;                    // +0x14C0, 1 while it is hungry
    int mHpLimitCount;              // +0x14C4, times that the HP fell below a limit (0x802C89B4)
    int mHpLimitReached;            // +0x14C8, 1 when the HP fell below a limit
    float mNowHungryRate;           // +0x14CC, debug label "NowHungryRate"
    CharaTask* mMouthChara;         // +0x14D0, the character in its mouth
    int mHasCannonball;             // +0x14D4, 1 if that character carried a cannonball (0x802CAE4C)
    GimmickCommon* mMouthGimmick;   // +0x14D8
    atn::Matrix3x4 mMouthMatrix;    // +0x14DC, place of the mouth
    int mTackleCount;               // +0x150C, tackles that are left
    int mTacklePointId;             // +0x1510, id of the point that the tackle goes to, -1: none
    int mUnk1514;                   // +0x1514, 0x802C7C64, only cleared
    int mAfterTackleAction;         // +0x1518
    atn::Vector3 mTackleGoal;       // +0x151C, end of the tackle
    int mJumpCount;                 // +0x1528, jumps since the last tackle
    int mJumpCountMax;              // +0x152C, the most jumps in a row
    atn::Vector3 mJumpMove;         // +0x1530, move of the jump in one frame
    int mJumpCheckWall;             // +0x153C, 0: the jump ignores the walls
    atn::D2A_Task* mUiPointSlash;   // +0x1540, "ui_point_slash"
    int mIsCannonAimed;             // +0x1544, 0x802C87F0: the cannon aims at its head while it eats
    atn::MindowsScopePtr mMindows;  // +0x1548, destroyed at 0x802C7D00
    int mDebugDisp;                 // +0x154C, debug label "DebugDisp"
    float mHungryJump;              // +0x1550, debug label "Hungry_Jump"
    float mHungryTackle;            // +0x1554, debug label "Hungry_Tackle"

private:
    // Inlined everywhere, the names are descriptive.
    void ResetAction();
    int SelectTacklePoint() const;  // inlined in Em208Queen::StartTackle, the name is descriptive
    void SetAction(int mode);
    void StartRoar();
    void StartCatch();
    void UpdateRoar();
    void UpdateEat();
};

#endif  // EM208QUEEN_H
