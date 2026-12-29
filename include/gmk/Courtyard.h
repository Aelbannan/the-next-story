#pragma once
#ifndef GMK_COURTYARD_H
#define GMK_COURTYARD_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"

namespace gmk {

// sizeof 0x5D8 (allocation in Courtyard::SetTask). Vtable 0x8078DDC0.
// Motion 0 plays in STATE_MOVE and backwards in STATE_MOVE_BACK.
class Courtyard : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0, STATE_BEFORE = 1, STATE_MOVE_REQUEST = 2, STATE_MOVE = 3, STATE_AFTER = 4, STATE_MOVE_BACK = 5
    };
    Courtyard(atn::Task* parent, int id, int no) : GimmickCommon(parent, id, no), mModel(8, 0x20) {
        mState = STATE_INIT;
    }
    virtual ~Courtyard();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static Courtyard* SetTask(atn::Task* parent, int id, int no);  // 0x8041C09C

private:
    void SetColliMatrix();

    atn::Model mModel;         // +0xF4
    atn::ColliObject mColli;   // +0x4C4, active until motion 0 is over
    atn::ColliObject mColli2;  // +0x54C, active after motion 0
};

}  // namespace gmk

#endif  // GMK_COURTYARD_H
