#pragma once
#ifndef EM202_01_BSPIDER_H
#define EM202_01_BSPIDER_H

#include "EnemyTask.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"

// sizeof 0x1540 (operator new before 0x805A560C). Constructor 0x8026FC0C, destructor 0x8026FDD0, vtable 0x80784F48.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em202_01_BSpider : public EnemyTask {
public:
    // Values of mNeedleState. Names descriptive.
    enum { NEEDLE_START = 0, NEEDLE_CHARGE = 1, NEEDLE_SHOOT = 2 };
    // Values of mActionMode from 6 on. Names descriptive, the same attacks as in Em202Spider; 7 and 9 have no code of
    // their own.
    enum {
        ACTION_MODE_CROW = 6, ACTION_MODE_JUMP_ATTACK = 7, ACTION_MODE_TACKLE = 8, ACTION_MODE_JUMP = 9,
        ACTION_MODE_NEEDLE = 10, ACTION_MODE_TURN = 11, ACTION_MODE_MOVE_TO_POINT = 12, ACTION_MODE_GUARDED = 13,
        ACTION_MODE_STUN = 14
    };

    Em202_01_BSpider(atn::Task* parent, int charaId);

    virtual ~Em202_01_BSpider();                    // slot 0  0x8026FDD0
    virtual bool Query();                           // slot 1  0x8026FECC
    virtual void Execute();                         // slot 2  0x8026FFE4
    virtual void Draw();                            // slot 3  0x80270500
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80270774
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802709E0
    virtual void StartGuarded(int noPush);          // slot 29 0x80271074
    virtual void ControlDead();                     // slot 57 0x80271654

    void UpdateMove();                             // 0x80270B8C, name descriptive: moves the spider
    void UpdateNeedle();                           // 0x80271104, name descriptive: ACTION_MODE_NEEDLE
    static void GetPartyCenter(atn::Vector3& position);
    void UpdateTurn();                             // 0x802714B0, name descriptive: ACTION_MODE_TURN
    void StartCrow(CharaTask* target);             // 0x8027179C, name descriptive: starts ACTION_MODE_CROW
    void StartTackle(CharaTask* target);           // 0x80271AA4, name descriptive: starts ACTION_MODE_TACKLE
    void StartNeedle(CharaTask* target);           // 0x80271DAC, name descriptive: starts ACTION_MODE_NEEDLE
    void StartMoveToPoint();  // 0x802721A0, name descriptive: starts ACTION_MODE_MOVE_TO_POINT, moves to a point
    // 0x8027232C, name descriptive: starts ACTION_MODE_TURN unless the target is in front; returns whether
    int StartTurn(CharaTask* target, int mode);
    void StartDeath();                             // 0x80272660, name descriptive: starts ACTION_MODE_DEAD

    // Always inlined; the names are descriptive.
    float GetDistance(const CharaTask* target) const;
    void ResetAction();
    void StopEffects();
    void StartWait();
    void StartStun();

    CharaTask* mTarget;                   // +0x14B0, 0x8026FC44
    int mActionTimer;                     // +0x14B4, frames in the current action
    int mUnk14B8;                         // +0x14B8, 0x8026FC4C, only set by the constructor
    int mPointIndex;                      // +0x14BC, index of the point it moves to
    int mUnk14C0;                         // +0x14C0, 0x8026FC54, only set by the constructor
    int mNeedleChargeFrame;               // +0x14C4, frames of the needle charge
    int mAttackCount;                     // +0x14C8, attacks since the last move to a point
    unsigned char mUnk14CC[0x4];          // +0x14CC, never used
    int mNeedleState;                     // +0x14D0, state of the needle attack
    unsigned char mUnk14D4[0x4];          // +0x14D4, never used
    int mAfterTurnAction;                 // +0x14D8
    int mTurnProgress;                    // +0x14DC
    float mTurnStartRotation;             // +0x14E0, rotation at the start of the turn
    float mTurnEndRotation;               // +0x14E4, rotation at the end of the turn
    CharaTask* mTurnTarget;               // +0x14E8
    int mUnk14EC;                         // +0x14EC, 0x8026FC6C, only set by the constructor
    atn::Color mBodyColor;                // +0x14F0
    atn::EffFile mSk002bEff;              // +0x1500, constructed at 0x8026FC80
    atn::EfpFile mUc001Efp;               // +0x150C, constructed at 0x8026FC88
    atn::EfpFile mSk002dEfp;              // +0x1518, constructed at 0x8026FC90
    atn::EfpFile mUc007Efp;               // +0x1524, constructed at 0x8026FC98
    atn::EfpFile mSc00301bEfp;            // +0x1530, constructed at 0x8026FCA0
    atn::SoundHandle mNeedleChargeSound;  // +0x153C, constructed at 0x8026FCA8
};

#endif  // EM202_01_BSPIDER_H
