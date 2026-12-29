#ifndef GMK_PLAYEFFECT_H
#define GMK_PLAYEFFECT_H

#include "GimmickCommon.h"
#include "atn/SoundHandle.h"
#include "gmk/PlayEffectPart.h"

namespace gmk {

// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class PlayEffect : public GimmickCommon {
public:
    PlayEffect(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no), mIsOn(0), mInitState(1), mModel(0) {
        mState = 0;
    }
    virtual ~PlayEffect();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    enum { FLAG_EFF_REFLECT = 1 };  // bit of mEffectFlags, name from the word of the line FLAG (0x807523C7)

    static PlayEffect* SetTask(atn::Task* parent, int id, int no);

private:
    void UpdateEffect(int mode);

    int mIsOn;                       // +0xF4
    PlayEffectElem mItems[2];         // +0xF8
    atn::SoundHandle mSound;         // +0x168
    unsigned int mEffectFlags;       // +0x16C, not set by the constructor, csv FLAG
    int mInitState;                  // +0x170, csv INIT
    atn::Model* mModel;              // +0x174
};

} // namespace gmk

#endif // GMK_PLAYEFFECT_H
