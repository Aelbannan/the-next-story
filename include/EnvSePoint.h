#pragma once
#ifndef ENVSEPOINT_H
#define ENVSEPOINT_H

#include "EnvSeBase.h"

// sizeof 0x68 (0x8036111C). Primary vtable 0x80789E10.
class EnvSePoint : public EnvSeBase {
public:
    EnvSePoint(atn::Task* parent, int index)
        : EnvSeBase(parent, index, EnvSeParam::ENV_SE_TYPE_POINT), mIsLinePoint(0) {}
    virtual ~EnvSePoint();               // slot 0 0x803611E8
    virtual bool Query();                // slot 1 0x803612DC
    virtual void Execute();              // slot 2 0x803612E0
    virtual void Draw();                 // slot 3 0x803612F4
    virtual void ParseParam(atn::Csv* csv);  // slot 5 0x8036126C, position

    static EnvSePoint* SetTask(atn::Task* parent, int index);  // 0x8036111C, name descriptive

    void SetIsLinePoint(int isLinePoint) { mIsLinePoint = isLinePoint; }  // weak at 0x8035FC08, name descriptive

    int mIsLinePoint;  // +0x64, not played and not drawn when set
};

#endif  // ENVSEPOINT_H
