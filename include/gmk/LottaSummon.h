#pragma once
#ifndef GMK_LOTTASUMMON_H
#define GMK_LOTTASUMMON_H

#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x148 (allocation in LottaSummon::SetTask). Vtable 0x8078F008.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class LottaSummon : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum { STATE_OFF = 1, STATE_READY = 2, STATE_SUMMON = 3, STATE_SUMMONED = 4 };
    LottaSummon(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no), mPoint(0), mChara(0), mIsEnabled(1), mIsPlayerNear(0), mBlowTimer(0) {
        mState = STATE_OFF;
    }
    virtual ~LottaSummon();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static LottaSummon* SetTask(atn::Task* parent, int id, int no);  // 0x8043A770
    static LottaSummon* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8043A850

private:
    atn::EfpFile mEfp[5];            // +0xF4
    const gs::GimmickPoint* mPoint;  // +0x130, only set by the SetTask that takes a point
    CharaTask* mChara;               // +0x134
    int mIsEnabled;                  // +0x138
    int mIsPlayerNear;               // +0x13C
    int mBlowTimer;                  // +0x140
    unsigned char mUnk144[4];        // +0x144, never used
};

}  // namespace gmk

#endif  // GMK_LOTTASUMMON_H
