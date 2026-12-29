#pragma once
#ifndef ENVSESPHERE_H
#define ENVSESPHERE_H

#include "EnvSeBase.h"
#include "atn/Vector3.h"

// Sound that comes from the surface of a sphere, sizeof 0x78 (0x80362278). Primary vtable 0x80789D80.
class EnvSeSphere : public EnvSeBase {
public:
    EnvSeSphere(atn::Task* parent, int index) : EnvSeBase(parent, index, EnvSeParam::ENV_SE_TYPE_SPHERE) {}
    virtual ~EnvSeSphere();              // slot 0 0x80362344
    virtual bool Query();                // slot 1 0x8036243C
    virtual void Execute();              // slot 2 0x80362440
    virtual void Draw();                 // slot 3 0x80362598
    virtual void ParseParam(atn::Csv* csv);  // slot 5 0x803623C8, centre and radius

    static EnvSeSphere* SetTask(atn::Task* parent, int index);  // 0x80362278, name descriptive

private:
    atn::Vector3 mCenter;  // +0x64
    float mRadius;         // +0x70
};

#endif  // ENVSESPHERE_H
