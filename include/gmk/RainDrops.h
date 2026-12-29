#ifndef GMK_RAINDROPS_H
#define GMK_RAINDROPS_H

#include "GimmickCommon.h"
#include "MapPartsRain.h"
#include "atn/EfpFile.h"

#include <string.h>

namespace gmk {

// sizeof 0x188.
class RainDrops : public GimmickCommon {
public:
    RainDrops(atn::Task* parent, int id, int no) : GimmickCommon(parent, id, no), mPrevState(0) {
        mState = 0;
        memset(mTasks, 0, sizeof(mTasks));
    }
    virtual ~RainDrops();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);

    static RainDrops* SetTask(atn::Task* parent, int id, int no);

private:
    int mPrevState;              // +0xF4
    atn::EfpFile mEfps[9];       // +0xF8
    MapPartsRain* mTasks[9];     // +0x164
};

} // namespace gmk

#endif // GMK_RAINDROPS_H
