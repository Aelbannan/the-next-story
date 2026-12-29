#pragma once
#ifndef ATN_MINDOWSINT_H
#define ATN_MINDOWSINT_H

#include "atn/MindowsCommon.h"

namespace atn {

class MindowsInt : public MindowsCommon {
public:
    inline MindowsInt(MindowsCommon* parent, const char* name, int* value, int min, int max, int step)
        : MindowsCommon(parent, name) {
        mValue = value;
        mMin = min;
        mMax = max;
        mStep = step;
        mText[0] = 0;
    }

    virtual ~MindowsInt() {}
    virtual void ClearText();
    virtual void CommitText();
    virtual void Activate();
    virtual void Draw(const MindowsDrawParam* param, int indent, int* rowCounter);

    int* mValue;       // +0x58
    int mMin;          // +0x5C
    int mMax;          // +0x60
    int mStep;         // +0x64
    char mText[64];    // +0x68
};

}  // namespace atn

#endif  // ATN_MINDOWSINT_H
