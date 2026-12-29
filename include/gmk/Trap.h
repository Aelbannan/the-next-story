#pragma once
#ifndef GMK_TRAP_H
#define GMK_TRAP_H

#include "CharaManager.h"
#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

#include <string.h>

namespace gmk {

// Trap with a bat that holds on to a node of the player. sizeof 0x5D8 (allocation in Trap::SetTask). Vtable 0x8078D788.
// States: 1 hidden, 2 takes hold, 3 holds on, 4 the player got free, 5 lets go, 6 gone.
class Trap : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,             // Execute calls Start
        STATE_WAIT = 1,
        STATE_CATCH = 2,
        STATE_CAUGHT = 3,           // until the player has shaken the bat off
        STATE_RELEASE_REQUEST = 4,
        STATE_RELEASE = 5,
        STATE_END = 6
    };
    Trap(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mModel(8, 0x20), mPoint(point), mTimer(0),
          mDamageRate(1.0f), mPlayer(0) {
        memset(mParentNode, 0, sizeof(mParentNode));
        mState = STATE_INIT;
    }
    virtual ~Trap();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);

    static Trap* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80410A68

private:
    atn::Model mModel;               // +0xF4
    const gs::GimmickPoint* mPoint;  // +0x4C4
    int mTimer;                      // +0x4C8, runs down only while the player shakes the stick
    float mDamageRate;               // +0x4CC, a percentage in the gimmick point; passed to CharaTask::StartTrapBat
    PlayerTask* mPlayer;             // +0x4D0
    char mParentNode[0x100];         // +0x4D4, "PARENT_NODE", the trap follows this node of the player
};

}  // namespace gmk

#endif  // GMK_TRAP_H
