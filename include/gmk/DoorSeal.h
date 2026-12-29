#pragma once
#ifndef GMK_DOORSEAL_H
#define GMK_DOORSEAL_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"

namespace gmk {

class DoorSeal : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0, STATE_SEALED = 1, STATE_OPEN_REQUEST = 2, STATE_OPENING = 3, STATE_OPENED = 4, STATE_CLOSING = 5
    };
    DoorSeal(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no), mModel(8, 0x20), mModelAfter(8, 0x20) {
        mState = STATE_INIT;
    }
    virtual ~DoorSeal();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static DoorSeal* SetTask(atn::Task* parent, int id, int no);

private:
    atn::Model mModel;           // +0xF4, shown in STATE_SEALED
    atn::Model mModelAfter;      // +0x4C4
    atn::ColliObject mColli;     // +0x894
    atn::EfpFile mEfp;           // +0x91C
};

} // namespace gmk

#endif // GMK_DOORSEAL_H
