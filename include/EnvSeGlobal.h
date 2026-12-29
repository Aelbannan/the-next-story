#pragma once
#ifndef ENVSEGLOBAL_H
#define ENVSEGLOBAL_H

#include "EnvSeBase.h"

// Sound that is heard everywhere, sizeof 0x68 (0x80362CC4). Primary vtable 0x80789CF0.
class EnvSeGlobal : public EnvSeBase {
public:
    EnvSeGlobal(atn::Task* parent, int index) : EnvSeBase(parent, index, EnvSeParam::ENV_SE_TYPE_GLOBAL) {}
    virtual ~EnvSeGlobal();              // slot 0 0x80362D90
    virtual bool Query();                // slot 1 0x80362E84
    virtual void Execute();              // slot 2 0x80362E88
    virtual void Draw();                 // slot 3 0x80362E8C
    virtual void ParseParam(atn::Csv* csv);  // slot 5 0x80362E14, position
    virtual bool IsHearable();           // slot 6 0x8036327C, always true

    static EnvSeGlobal* SetTask(atn::Task* parent, int index);  // 0x80362CC4, name descriptive
};

#endif  // ENVSEGLOBAL_H
