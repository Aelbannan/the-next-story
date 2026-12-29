#pragma once
#ifndef EM205OGRE_H
#define EM205OGRE_H

#include "SpecialEnemyBase.h"
#include "atn/EffFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include <boost/scoped_ptr.hpp>

struct SkillEffect;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1518 (operator new before 0x805A5814). Constructor 0x802B77AC, destructor 0x802BA898, vtable 0x807863B4.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em205Ogre : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that update them and the words of the csv
    // file in the comments.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_WAIT = 7,
        ACTION_MODE_APPROACH = 8,
        ACTION_MODE_SWING = 9,                // SkillId and SwingSkillId
        ACTION_MODE_SPIT = 10,                // SpitSkillId
        ACTION_MODE_MOVE_TO_HEAL_CIRCLE = 11  // HealCircleMoveHpMin
    };
    Em205Ogre(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em205Ogre() {}                               // slot 0  0x802BA898
    virtual bool Query();                                 // slot 1  0x802B7970
    virtual void Execute();                               // slot 2  0x802B7CE0
    virtual void Draw();                                  // slot 3  0x802B7DE8
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x802B9BC8
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802B7E60
    virtual void InitDamageSphere();                      // slot 18 0x802B9DB4
    virtual void UpdateDamageSphere();                    // slot 19 0x802BA5E0
    virtual void StartGuarded(int noPush);                // slot 29 0x802B7F04
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x802BA64C
    // slot 43 0x802BA67C
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual void StartIdle();                             // slot 61 0x802B7F4C
    virtual void SetActionMode(int mode);                 // slot 62 0x802B7F94
    virtual void UpdateActionMode();                      // slot 63 0x802B8398
    virtual void UpdateAction();                          // slot 64 0x802B8AA4
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x802B7DEC

    // 0x802B7AF8, name descriptive: reads the special parameter file
    void ReadSpecialParameter(const char* text, unsigned int size);
    // The next three are always inlined; their names are descriptive.
    void SetAttackDirection();
    int GetHpPercent() const;
    bool IsHealCircleMove() const;

    void UpdateColliShapes();  // 0x802B98B0, name descriptive
    void FindHealCircle();  // 0x802B9C5C, name descriptive

    // The members with a label are read from the parameter file under that name.
    CharaTask* mTarget;             // +0x14D4, target of the current action
    atn::Vector3 mAttackDirection;  // +0x14D8
    float mAttackDistance;          // +0x14E4, label "AttackDistance"
    int mSkillId;                   // +0x14E8, label "SkillId"
    int mSwingSkillId;              // +0x14EC, label "SwingSkillId"
    int mSpitSkillId;               // +0x14F0, label "SpitSkillId"
    int mWaitFrame;                 // +0x14F4, label "WaitFrame"
    SkillEffect* mHealCircle;       // +0x14F8, nearest healing circle, the name is descriptive
    int mGoToHealCircle;            // +0x14FC, 1 while the ogre goes to a healing circle
    int mHealCircleMoveHpMin;       // +0x1500, label "HealCircleMoveHpMin", percent
    int mHealCircleMoveHpMax;       // +0x1504, label "HealCircleMoveHpMax", percent
    atn::MindowsScopePtr mMindows;  // +0x1508, destroyed at 0x802BA8F0
    int mUnk150C;                   // +0x150C, 0x802B7840, possibly the folder returned by CreateFolder; only set by
                                    // the constructor
    int mIsSphere1Hit;              // +0x1510, AttackInfo::mDamageSphereNo of the last hit was 1, the head
    boost::scoped_ptr<atn::EffFile> mGm001000a02Eff;  // +0x1514, only in map dg010_02
};

#endif  // EM205OGRE_H
