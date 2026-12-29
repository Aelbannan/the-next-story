#pragma once
#ifndef GMK_AUGUR_H
#define GMK_AUGUR_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x150 (allocation in Augur::SetTask). Vtable 0x8078DFB0.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Augur : public GimmickCommon {
public:
    Augur(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8041EBF4
    virtual ~Augur();
    virtual bool Query();
    virtual void Execute();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static Augur* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8041EB80

private:
    // Values of mActionState, an enum in the game (the choice between 6 and 7 at 0x8041F2AC).
    // The names are descriptive.
    enum State {
        STATE_WAIT = 2,
        STATE_CALL = 3,
        STATE_SIT = 4,
        STATE_TELL = 5,
        STATE_RESULT_A = 6,
        STATE_RESULT_B = 7,
        STATE_END = 8,
        STATE_PLAYER = 9,
    };

    void FindAugurChara();               // 0x8041EE28
    CharaTask* FindNextChara(CharaTask* exclude);  // 0x8041F434, name descriptive
    void SetState(int state);            // 0x8041F6A4, name descriptive
    // Inlined in Augur::SetState, the name is descriptive.
    void SetMotion(atn::Model* model, int motionNo, int loop) {
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotionSpeed(0, 1.0f);
        model->SetMotion(0, motionNo, 0.0f, loop, 1, 0.1f, 1);
    }

    const gs::GimmickPoint* mPoint;  // +0xF4
    int mActionState;                // +0xF8
    int mResultTimer;                // +0xFC, counted down in STATE_RESULT_A and _B, never read
    int mMovePoint;                  // +0x100
    atn::Vector3 mWaitPosition;      // +0x104
    atn::Vector3 mWaitRotation;      // +0x110
    CharaTask* mAugurChara;          // +0x11C
    CharaTask* mCustomer;            // +0x120
    CharaTask* mLastCustomer;        // +0x124
    int mLastCustomerCharaId;        // +0x128
    atn::Vector3 mMoveStep;          // +0x12C
    atn::Vector3 mRotationStep;      // +0x138
    unsigned char mUnk144[4];        // +0x144, never used
    int mUnk148;                     // +0x148, only set by the constructor
    unsigned char mUnk14C[4];        // +0x14C, never used
};

}  // namespace gmk

#endif  // GMK_AUGUR_H
