#pragma once
#ifndef CHR_CONTROL_LOOK_AROUND_H
#define CHR_CONTROL_LOOK_AROUND_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781698.
class ControlLookAround : public ControlBase {
public:
    ControlLookAround(CharaTask* owner, int time);  // 0x801BC288
    virtual int Execute();  // slot 1, 0x801BC3B4

private:
    int mTimer;  // +0x08
};

// Vtable 0x80781620.
class ControlLookAroundEgg : public ControlBase {
public:
    ControlLookAroundEgg(CharaTask* owner, int time);  // 0x801BC410
    virtual int Execute();  // slot 1, 0x801BC4F4

private:
    int mTime;   // +0x08, only set by the constructor
};

}  // namespace chr

#endif  // CHR_CONTROL_LOOK_AROUND_H
