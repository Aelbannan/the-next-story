#pragma once
#ifndef ENVSELINE_H
#define ENVSELINE_H

#include "EnvSeBase.h"
#include "atn/SimpleArray.h"

// Sound that follows the nearest point of several line segments, sizeof 0x70 (0x80361414).
// Primary vtable 0x80789DC8.
class EnvSeLine : public EnvSeBase {
public:
    EnvSeLine(atn::Task* parent, int index) : EnvSeBase(parent, index, EnvSeParam::ENV_SE_TYPE_LINE) {}
    virtual ~EnvSeLine();                // slot 0 0x80361CA4
    virtual bool Query();                // slot 1 0x80361D50
    virtual void Execute();              // slot 2 0x80361D54
    virtual void Draw();                 // slot 3 0x8036205C
    virtual void ParseParam(atn::Csv* csv);  // slot 5 0x803614E8, list of segments

    static EnvSeLine* SetTask(atn::Task* parent, int index);  // 0x80361414, name descriptive

private:
    atn::SimpleArray<int> mLines;  // +0x64, indices into EnvSeManager::mLines (0x80361DF4)
};

#endif  // ENVSELINE_H
