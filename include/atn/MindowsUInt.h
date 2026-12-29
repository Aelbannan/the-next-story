#pragma once
#ifndef ATN_MINDOWSUINT_H
#define ATN_MINDOWSUINT_H

#include "atn/MindowsCommon.h"

namespace atn {

class MindowsUInt : public MindowsCommon {
public:
    inline MindowsUInt(MindowsCommon* parent, const char* name, unsigned int* value, unsigned int min,
                       unsigned int max, unsigned int step)
        : MindowsCommon(parent, name) {
        mValue = value;
        mMin = min;
        mMax = max;
        mStep = step;
        mText[0] = 0;
    }

    virtual ~MindowsUInt() {}
    virtual void ClearText();
    virtual void CommitText();
    virtual void Activate();
    virtual void Draw(const MindowsDrawParam* param, int indent, int* rowCounter);

    unsigned int* mValue;    // +0x58
    unsigned int mMin;       // +0x5C
    unsigned int mMax;       // +0x60
    unsigned int mStep;      // +0x64
    char mText[64];          // +0x68
};

}  // namespace atn

#endif  // ATN_MINDOWSUINT_H
