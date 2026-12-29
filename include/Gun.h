#pragma once
#ifndef GUN_H
#define GUN_H

#include "Arms.h"

// Crossbow, sizeof 0x2AC. Vtable 0x8078F228.
// The names of the members are descriptive, unless a comment says something else.
class Gun : public Arms {
public:
    Gun(int category, int number, int c, CharaTask* owner, int unused);  // 0x8043F028

    virtual ~Gun();          // slot 0, 0x8043F0F4
    virtual int IsLoading();  // slot 1, 0x8043F178
    virtual void DrawRegister();  // slot 3, 0x8043F24C: draws the banana in place of the arrow, too
    virtual void VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId);  // slot 4, 0x8043F244

    boost::scoped_ptr<atn::ModelBase> mArrowModel;  // +0x2A8, "it090_00.model", the banana; player and Elza only
};

#endif  // GUN_H
