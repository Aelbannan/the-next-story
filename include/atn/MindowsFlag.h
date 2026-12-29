#pragma once
#ifndef ATN_MINDOWSFLAG_H
#define ATN_MINDOWSFLAG_H

#include "atn/MindowsCommon.h"

namespace atn {

class MindowsFlag : public MindowsCommon {
public:
    inline MindowsFlag(MindowsCommon* parent, const char* name, unsigned int* value, unsigned int mask)
        : MindowsCommon(parent, name, 1) {
        mValue = value;
        mMask = mask;
    }

    virtual ~MindowsFlag() {}
    virtual void Activate();
    virtual void Draw(const MindowsDrawParam* param, int indent, int* rowCounter);

    unsigned int* mValue;  // +0x58
    unsigned int mMask;    // +0x5C
};

}  // namespace atn

#endif  // ATN_MINDOWSFLAG_H
