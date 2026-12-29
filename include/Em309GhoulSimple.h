#pragma once
#ifndef EM309GHOULSIMPLE_H
#define EM309GHOULSIMPLE_H

#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1658 (operator new before 0x805A5744). Constructor 0x80305C74, destructor 0x8030A07C, vtable 0x80787DF0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em309GhoulSimple : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, the attacks and SUMMON after the words of the csv file.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_WAIT = 7,
        ACTION_MODE_APPROACH = 8,
        ACTION_MODE_ATTACK_NORMAL = 9,
        ACTION_MODE_ATTACK_NORMAL_2 = 10,  // mAttackNormal2, SKILL_ID_GHOUL_ALL_AROUND
        ACTION_MODE_ATTACK_LONG = 11,
        ACTION_MODE_ATTACK_ROLLING = 12,
        ACTION_MODE_HEAD_ATTACKED = 13,
        ACTION_MODE_SUMMON = 14            // SummonEnemy
    };
    // An enemy that is called, sizeof 0x08. The name is descriptive.
    struct SummonEnemy {
        SummonEnemy() : mEnemyId(0), mSummonWarpPoint(0) {}

        int mEnemyId;  // +0x00, argument of CharaManager<EnemyTask>::FindByScriptId
        int mSummonWarpPoint;  // +0x04, id of the point where the enemy appears
    };

    // An attack with its waiting time, sizeof 0x10. The name is descriptive.
    struct AttackParam {
        AttackParam() : mSkillId(0), mChargeTime(0), mCoolTime(0), mCoolTimer(0) {}

        int mSkillId;     // +0x00
        int mChargeTime;  // +0x04
        int mCoolTime;    // +0x08
        int mCoolTimer;   // +0x0C
    };

    Em309GhoulSimple(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em309GhoulSimple() {}                        // slot 0  0x8030A07C
    virtual bool Query();                                 // slot 1  0x80305EDC
    virtual void Execute();                               // slot 2  0x8030646C
    virtual void Draw();                                  // slot 3  0x803066F0
    virtual void UpdateCollision();                       // slot 6  0x80308D14
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x80309E6C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x803067E0
    virtual void InitDamageSphere();                      // slot 18 0x80308E6C
    virtual void UpdateDamageSphere();                    // slot 19 0x80309698
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x80309704
    virtual float GetConditionEffScale() const { return 3.0f; }  // slot 34 0x8030A074
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x803097AC
    // slot 43 0x803098D0
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual void StartIdle();                             // slot 61 0x80306AF8
    virtual void SetActionMode(int mode);                 // slot 62 0x80306B40
    virtual void UpdateActionMode();                      // slot 63 0x80306EB0
    virtual void UpdateAction();                          // slot 64 0x803073C4
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x803066F4

    void ReadParameter(const char* text, unsigned int size);  // 0x80306078, name descriptive: reads the csv file

    CharaTask* mTarget;                       // +0x14D4, 0x80306BD0
    void SetAttackDirection();   // inlined in 0x80306B40 (SetActionMode); the name is descriptive
    atn::Vector3 mAttackDirection;            // +0x14D8, 0x80306C88
    float mAttackDistance;                    // +0x14E4, debug label "AttackDistance"
    // Names from the csv labels. The debug folders of all attacks write mAttackNormal (0x80309F70, 0x80309FDC).
    AttackParam mAttackNormal;                // +0x14E8
    AttackParam mAttackNormal2;               // +0x14F8, attack of ACTION_MODE_ATTACK_NORMAL_2
    AttackParam mAttackLong;                  // +0x1508
    AttackParam mAttackRolling;               // +0x1518
    int mWaitFrame;                           // +0x1528, debug label "WaitFrame"
    atn::EfpFile mSk030bEfp;                  // +0x152C, constructed at 0x80305D0C
    int mSometimeAttackLong;                  // +0x1538, debug label "SometimeAttackLong"
    float mSpeed;                             // +0x153C, csv "Speed"
    atn::Vector3 mMoveDirection;              // +0x1540, 0x80306DD4
    atn::Vector3 mMoveRotation;               // +0x154C, a rotation (0x80309940)
    EventFlag mHeadAttackStartFlag;           // +0x1558, csv "HeadAttackStartFlag"
    EventFlag mHeadAttackNotifyFlag;          // +0x1560, csv "HeadAttackNotifyFlag"
    EventFlag mSummonNotifyFlag;              // +0x1568, csv "SummonNotifyFlag"
    int mHeadAttackHit;                       // +0x1570, hit by db::SKILL_ID_THRUST_GHOUL_HEAD (0x80306AC4)
    atn::static_vector<SummonEnemy, 8> mSummonEnemy;  // +0x1574, enemies that ACTION_MODE_SUMMON calls
    float mSummonHp;                          // +0x15B8, csv "SummonHp" / 100, -1 = never
    atn::static_string<128, char> mSummonEfp;  // +0x15BC, csv "SummonEfp"
    atn::EfpFile mSummonEfpFile;              // +0x163C, constructed at 0x80305DB0
    int mCanSummon;                           // +0x1648, 1 until the enemies are summoned
    int mQueryStep;                           // +0x164C, load state of Query
    atn::MindowsScopePtr mMindows;            // +0x1650, destroyed at 0x8030A0C4
    int mUnk1654;                             // +0x1654, 0x80305DCC, possibly the folder returned by CreateFolder; only
                                              // set by the constructor
};

#endif  // EM309GHOULSIMPLE_H
