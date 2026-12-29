#pragma once
#ifndef GMK_CANNON_H
#define GMK_CANNON_H

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/static_string.h"

namespace gmk {

// sizeof 0x930 (allocation in Cannon::SetTask). Vtable 0x8078D3C0.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Cannon : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0, STATE_CLOSED = 1, STATE_START_REQUEST = 2, STATE_START = 3, STATE_SHOOT_WAIT = 4,
        STATE_SHOOT = 5, STATE_CRUSH = 6, STATE_CRUSHED = 7
    };
    Cannon(atn::Task* parent, int id, int no);  // 0x804083A8
    virtual ~Cannon();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static Cannon* SetTask(atn::Task* parent, int id, int no);  // 0x80408324

private:
    atn::Model mModel;                      // +0xF4
    atn::Model mModelCrush;                 // +0x4C4
    atn::EfpFile mEfpShoot;                 // +0x894
    atn::EfpFile mEfpCrush;                 // +0x8A0
    int mShootWait;                         // +0x8AC, debug label "shootWait"
    int mShootWaitRand;                     // +0x8B0, debug label "shootWaitRand"
    int mShootTimer;                        // +0x8B4
    atn::static_string<32, char> mSeStart;  // +0x8B8, csv SE_PARAM
    atn::static_string<32, char> mSeShoot;  // +0x8D8, csv SE_PARAM
    atn::static_string<32, char> mSeCrush;  // +0x8F8, csv SE_PARAM
    int mUnk918;                            // +0x918, only set by the constructor
    float mUnk91C;                          // +0x91C, only set by the constructor
    float mUnk920;                          // +0x920, only set by the constructor
    atn::Vector3 mWindDirection;            // +0x924, debug label "windDirection"
};

}  // namespace gmk

#endif  // GMK_CANNON_H
