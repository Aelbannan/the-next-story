#ifndef GMK_CHARAOBJ_H
#define GMK_CHARAOBJ_H

#include "GimmickCommon.h"

namespace gmk {

class GmkChara;

// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class CharaObj : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum { STATE_INIT = 0, STATE_ACTIVE = 1 };
    static CharaObj* SetTask(atn::Task* parent, int id, int no);

    CharaObj(atn::Task* parent, int id, int no);
    virtual ~CharaObj();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

private:
    GmkChara* mChara;    // +0xF4
    int mHasFaceMotion;  // +0xF8
    float mUnkFC;        // +0xFC, only set by the constructor
};

}  // namespace gmk

#endif  // GMK_CHARAOBJ_H
