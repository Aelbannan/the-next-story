#pragma once
#ifndef EM002SKELTON_H
#define EM002SKELTON_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"

// sizeof 0x14D8 (operator new before 0x805A56A8). Constructor 0x8024A004, destructor 0x8024A090, vtable 0x807840A8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em002Skelton : public EnemyTask {
public:
    Em002Skelton(atn::Task* parent, int charaId);

    virtual ~Em002Skelton();                 // slot 0  0x8024A090
    virtual bool Query();                    // slot 1  0x8024A134
    virtual void SetDead();                  // slot 15 0x8024A608
    virtual void DamageReaction(AttackInfo& info);  // slot 56 0x8024A1E0
    virtual void ControlDeadNpc();           // slot 58 0x8024A4A0

    int mRestLife;           // +0x14B0, 0x8024A038: how often it still gets up again
    int mReviveWait;         // +0x14B4, 0x8024A03C: counter before it gets up again; nothing sets it
    atn::EfpFile mUc001Efp;  // +0x14B8, constructed at 0x8024A040
    atn::EfpFile mCm009Efp;  // +0x14C4, constructed at 0x8024A048
    int mUnk14D0;            // +0x14D0, 0x8024A050, only set by the constructor
    // +0x14D4: tail padding or an unused member
};

#endif  // EM002SKELTON_H
