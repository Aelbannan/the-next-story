#pragma once
#ifndef EM202MOTHERSSPIDER_H
#define EM202MOTHERSSPIDER_H

#include "Em202ForestSpider.h"
#include "atn/EfpFile.h"
#include "atn/Matrix3x4.h"
#include "atn/SoundHandle.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x19C8 (operator new before 0x805A616C). Constructor 0x80279860, destructor 0x80279930, vtable 0x807852E8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em202MothersSpider : public Em202ForestSpider {
public:
    Em202MothersSpider(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em202MothersSpider();                        // slot 0  0x80279930
    virtual bool Query();                                 // slot 1  0x802799C0
    virtual void Execute();                               // slot 2  0x8027A478
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8027AC38
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8027AF4C
    // slot 17 0x8027B118
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual void UpdateTarget();                          // slot 60 0x8027B1A4
    virtual void UpdateMove();                            // slot 61 0x8027B21C
    virtual void SelectAction();                          // slot 62 0x8027B748
    virtual void UpdateSwallow();                         // slot 68 0x8027BE3C
    virtual void StartSwallow();                          // slot 81 0x8027B8C8
    virtual const gs::WarpPoint* FindThreadPoint();    // slot 90 0x8027C80C
    virtual CharaTask* FindThreadTarget();                // slot 91 0x8027C8E4
    virtual void StartMoveSpitOut();                      // slot 92 0x8027C1D4, new
    virtual void UpdateMoveSpitOut();                     // slot 93 0x8027C244, new
    virtual void StartSpitOut();                          // slot 94 0x8027C2E0, new
    virtual void UpdateSpitOut();                         // slot 95 0x8027C38C, new

    const gs::WarpPoint* mSpitOutPoint;  // +0x1968, "SpitOutPoint" in the file (0x80279EC4)
    atn::Matrix3x4 mSwallowMatrix;  // +0x196C, place of the swallowed character
    int mMustSpitOut;               // +0x199C, 0x802798DC
    int mSpitOutTimer;              // +0x19A0, 0x8027C364
    int mInnerHitCount;             // +0x19A4, 0x802798E8: hits by the swallowed characters
    float mDamageRate;              // +0x19A8, "DamageRate" (0x80279DB0)
    int mSpitOutNum;                // +0x19AC, "SpitOutNum" (0x80279DD8)
    int mSpitOutTime;               // +0x19B0, "SpitOutTime" (0x80279E00)
    atn::EfpFile mSk002dEfp;        // +0x19B4, constructed at 0x802798AC
    atn::SoundHandle mSoundHandle;  // +0x19C0, constructed at 0x802798B4
    // +0x19C4: tail padding or an unused member

private:
    // Inlined; the name is descriptive.
    inline bool SetSpitOutFlag(const CharaTask* chara);
};

#endif  // EM202MOTHERSSPIDER_H
