#ifndef ATN_LOADMOTIONCOMMANDDATA_H
#define ATN_LOADMOTIONCOMMANDDATA_H

#include "atn/LoadCore.h"
#include "atn/MotionCommandData.h"

namespace atn {

class LoadMotionCommandData : public LoadCore {
public:
    explicit LoadMotionCommandData(const char* name) : LoadCore(name), mNeedsParse(1), mCallback(0), mHoldBuffer(0) {}
    virtual ~LoadMotionCommandData();
    virtual void Setup();

    unsigned int mNeedsParse;         // +0x5C: 1 until mCallback has read the file
    MotionCommandCallback mCallback;  // +0x60: reads the file
    // +0x64: not 0: the file stays in memory, see LH_MotionCommandData::SetHoldBuffer; never set
    char* mHoldBuffer;
    MotionCommandData mSub;           // +0x68
};

} // namespace atn

#endif // ATN_LOADMOTIONCOMMANDDATA_H
