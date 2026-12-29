#pragma once
#ifndef EM209BIGGOLEM_H
#define EM209BIGGOLEM_H

#include "Em209SmallGolem.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1558 (operator new before 0x805A5EFC). Constructor 0x802CCB20, destructor 0x802CCB7C, vtable 0x80786990.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
class Em209BigGolem : public Em209SmallGolem {
public:
    Em209BigGolem(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em209BigGolem();                       // slot 0  0x802CCB7C
    virtual void UpdateCollision();                 // slot 6  0x802CCD48
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x802CCBD4
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802CCC24
    virtual float GetConditionEffScale() const { return 3.0f; }  // slot 34 0x802CCFD0
    virtual void ControlDead();                     // slot 57 0x802CCE94

};

#endif  // EM209BIGGOLEM_H
