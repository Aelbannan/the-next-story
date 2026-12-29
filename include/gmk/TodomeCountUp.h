#pragma once
#ifndef GMK_TODOMECOUNTUP_H
#define GMK_TODOMECOUNTUP_H

#include "GimmickCommon.h"
#include "atn/static_vector.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x2118 (allocation in TodomeCountUp::SetTask). Vtable 0x8078EB70.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class TodomeCountUp : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,  // Execute calls Start
        STATE_OFF = 1,
        STATE_ON = 2,
        STATE_COUNT = 3  // order: mChara has defeated someone
    };
    struct SeName {
        char mName[64];
    };

    TodomeCountUp(atn::Task* parent, const gs::GimmickPoint* point);
    virtual ~TodomeCountUp();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);

    static TodomeCountUp* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8042F0B4

protected:
    const gs::GimmickPoint* mPoint;            // +0xF4
    CharaTask* mChara;                         // +0xF8
    int mScriptID;                             // +0xFC
    int mCount;                                // +0x100
    int mCountFlag;                            // +0x104
    atn::LH_Binary mSeFile;                    // +0x108
    atn::static_vector<SeName, 128> mSeNames;  // +0x110
    int mUnk2114;                              // +0x2114, never used
};

} // namespace gmk

#endif // GMK_TODOMECOUNTUP_H
