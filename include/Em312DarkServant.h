#pragma once
#ifndef EM312DARKSERVANT_H
#define EM312DARKSERVANT_H

#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"

class Em006DarkMaster;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1598 (operator new before 0x805A5BF0). Constructor 0x8030DA20, destructor 0x8030DC9C, vtable 0x80788220.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em312DarkServant : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, the attacks after the words of the csv file in the comments.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_MOVE_AROUND = 7,   // MoveRadius, around the master
        ACTION_MODE_APPROACH = 8,
        ACTION_MODE_ATTACK_VERT = 9,   // VertSkillId
        ACTION_MODE_ATTACK_HORZ = 10,  // HorzSkillId
        ACTION_MODE_ATTACK_ALL = 11,   // AttackAllSkillId
        ACTION_MODE_BREATH = 12,       // BreathSkillId
        ACTION_MODE_DOWN = 13          // DamageCountMax
    };
    // An attack with its waiting time, sizeof 0x10. The name is descriptive.
    struct AttackParam {
        AttackParam() : mSkillId(0), mUnk04(0), mCoolTime(0), mCoolTimer(0) {}

        int mSkillId;    // +0x00
        int mUnk04;      // +0x04, only set by the constructor
        int mCoolTime;   // +0x08
        int mCoolTimer;  // +0x0C
    };

    // The motion of an attack, sizeof 0x10. The name is descriptive.
    struct AttackMotion {
        // Values of mTurnType. How long the attack turns to the target. Names descriptive.
        enum {
            TURN_ALWAYS = 0,
            TURN_UNTIL_HIT = 1,
            TURN_START = 2       // the first 15 frames
        };
        AttackMotion() : mMotionNo(-1), mHitFrame(-1.0f), mHitId(-1), mTurnType(TURN_ALWAYS) {}

        int mMotionNo;    // +0x00, motion number (0x8030DA4C)
        float mHitFrame;  // +0x04
        int mHitId;       // +0x08, hit id, -1 for a new one
        int mTurnType;    // +0x0C, TURN_
    };

    Em312DarkServant(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em312DarkServant();                          // slot 0  0x8030DC9C
    virtual bool Query();                                 // slot 1  0x8030DD40
    virtual void Execute();                               // slot 2  0x8030E160
    virtual void Draw();                                  // slot 3  0x8030E258
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x80310098
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8030E36C
    virtual void StartIdle();                             // slot 61 0x8030E6C0
    virtual void SetActionMode(int mode);                 // slot 62 0x8030E710
    virtual void UpdateActionMode();                      // slot 63 0x8030EA28
    virtual void UpdateAction();                          // slot 64 0x8030F564
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x8030E26C

    // The names are descriptive.
    void ReadParameter(const char* text, unsigned int size);  // 0x8030DEB0, name descriptive: reads the settings
    bool IsDamageCountMax() const;          // 0x8030E490, name descriptive: has it taken mDamageCountMax hits
    void StartDownMode();                   // 0x8030E4AC, name descriptive: ACTION_MODE_DOWN
    void RecoverFromDown();                 // 0x8030E530, name descriptive: gets up again
    // 0x8030E5C8, name descriptive: clears the attack count of all servants of the master
    void ClearAttackCounts();
    void UpdateVisible();                   // 0x8030F380, name descriptive: appears and disappears
    // 0x8030FEAC, name descriptive: number of enemies of this servant in the radius
    int CountEnemiesInRange(float radius);
    void StartBreathEffect();               // 0x8030FFF0, name descriptive: starts the effect of the breath attack
    void StopBreathEffect();                // 0x80310084, name descriptive

    Em006DarkMaster* mMaster;   // +0x14D4, master, found by Query
    int mVisible;                    // +0x14D8, is it visible (Em312DarkServant::UpdateVisible)
    int mAttackCount;                // +0x14DC, number of attacks, up to mAttackCountMax
    int mDamageCount;                // +0x14E0, number of hits taken, up to mDamageCountMax
    float mMoveRadius;               // +0x14E4, debug label "MoveRadius"
    float mAttackLength;             // +0x14E8, debug label "AttackLength"
    AttackParam mAttackParams[4];    // +0x14EC, by action mode from 9,
                                     // debug labels "SkillId" (+0x00) and "CoolTime" (+0x08)
    AttackMotion mAttackMotions[4];  // +0x152C, by action mode from 9
    int mBreathIntervalTimer;        // +0x156C, time until the next breath attack
    int mBreathIntervalInit;         // +0x1570, debug label "BreathIntervalInit"
    int mBreathInterval;             // +0x1574, debug label "BreathInterval"
    int mAttackCountMax;             // +0x1578, debug label "AttackCountMax"
    int mDamageCountMax;             // +0x157C, debug label "DamageCountMax"
    atn::EfpFile mBs007aEfp;         // +0x1580, constructed at 0x8030DB40
    atn::EfpFile mBs027aEfp;         // +0x158C, constructed at 0x8030DB48
};

#endif  // EM312DARKSERVANT_H
