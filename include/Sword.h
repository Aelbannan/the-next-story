#pragma once
#ifndef SWORD_H
#define SWORD_H

#include "Arms.h"

// All other weapons, sizeof 0x2A8. Vtable 0x807975E8.
class Sword : public Arms {
public:
    Sword(int category, int number, int c, CharaTask* owner, int unused);  // 0x805A6A84

    virtual ~Sword();        // slot 0, 0x805A6AC0
    virtual int IsLoading();  // slot 1, 0x805A6B18
    virtual void VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId);  // slot 4, 0x805A6B54
};

#endif  // SWORD_H
