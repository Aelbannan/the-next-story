#pragma once
#ifndef CHR_CONTROL_DETECT_H
#define CHR_CONTROL_DETECT_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x807802C0.
class ControlDetect : public ControlBase {
public:
    ControlDetect(CharaTask* owner, int time);  // 0x801B0710
    virtual int Execute();  // slot 1, 0x801B07D4
    virtual bool EnableControlMotion();  // slot 13, 0x801B0D00

private:
    int mTimer;  // +0x08
};

// Vtable 0x80780248.
class ControlDetectHateAtt : public ControlBase {
public:
    ControlDetectHateAtt(CharaTask* owner);  // 0x801B0854
    virtual int Execute();  // slot 1, 0x801B0920
};

}  // namespace chr

#endif  // CHR_CONTROL_DETECT_H
