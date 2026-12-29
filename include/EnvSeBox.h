#pragma once
#ifndef ENVSEBOX_H
#define ENVSEBOX_H

#include "EnvSeBase.h"
#include "atn/ColliBox.h"

// Sound that comes from the surface of a box, sizeof 0xA8 (0x803626A8). Primary vtable 0x80789D38.
// The names of the members are descriptive, unless a comment says something else.
class EnvSeBox : public EnvSeBase {
public:
    EnvSeBox(atn::Task* parent, int index) : EnvSeBase(parent, index, EnvSeParam::ENV_SE_TYPE_BOX) {}
    virtual ~EnvSeBox();                 // slot 0 0x80362774
    virtual bool Query();                // slot 1 0x80362924
    virtual void Execute();              // slot 2 0x80362928
    virtual void Draw();                 // slot 3 0x80362B94
    virtual void ParseParam(atn::Csv* csv);  // slot 5 0x803627F8

    static EnvSeBox* SetTask(atn::Task* parent, int index);  // 0x803626A8, name descriptive

private:
    atn::Box mBox;            // +0x64, half size, rotation about y and centre
    float mRadius;            // +0xA0, length of mBox.mHalfSize (0x8036290C)
};

#endif  // ENVSEBOX_H
