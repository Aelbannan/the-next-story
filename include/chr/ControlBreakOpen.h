#pragma once
#ifndef CHR_CONTROL_BREAK_OPEN_H
#define CHR_CONTROL_BREAK_OPEN_H

#include "chr/ControlBase.h"

class GimmickCommon;

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077CC88.
class ControlBreakOpen : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_START = 0, STEP_PRESS = 1, STEP_END = 2 };
    ControlBreakOpen(CharaTask* owner, GimmickCommon* gimmick);  // 0x80187D04
    virtual int Execute();  // slot 1, 0x80187E2C
    virtual void Cancel();  // slot 5, 0x80187FF4

private:
    int mStep;                // +0x08, step: 0, 1, 2
    GimmickCommon* mGimmick;  // +0x0C
    int mRestPressCount;      // +0x10, button presses that are left, starts at 20
};

}  // namespace chr

#endif  // CHR_CONTROL_BREAK_OPEN_H
