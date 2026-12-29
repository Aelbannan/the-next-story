#ifndef ATN_LOADMOTIONSET_H
#define ATN_LOADMOTIONSET_H

#include "atn/LoadCore.h"
#include "atn/Model.h"
#include "atn/Motion.h"
#include "atn/MotionSetRefHolder.h"
#include "atn/SimpleArray.h"

namespace atn {

// sizeof 0x10. The name is descriptive.
struct MotionSetEntry {
    int mMotionNo;   // +0x00
    Motion mMotion;  // +0x04

    ~MotionSetEntry();
};

// Member names without a source in their comment are descriptive.
class LoadMotionSet : public LoadCore {
public:
    explicit LoadMotionSet(const char* name) : LoadCore(name), mGetMotionNo(0), mIsParsed(0), mSkipPack(0) {}
    virtual ~LoadMotionSet();
    virtual void Setup();

    // Inlined in 0x804776F4, the name is that of LH_MotionSet.
    void LoadMotion(Model& model) {
        for (unsigned int i = 0; i < mEntries.size(); i++) {
            model.CopyMotion(mEntries[i].mMotionNo, mEntries[i].mMotion);
        }
    }

private:
    void Parse();  // 0x80476ED4, name descriptive: reads the text file and requests the motions

public:

    SimpleArray<MotionSetEntry> mEntries; // +0x5C
    int (*mGetMotionNo)(const char* name);  // +0x64: number of a motion by its name
    unsigned int mIsParsed;            // +0x68, the text file is read and the motions are requested
    MotionSetRefHolder mRefHolder;     // +0x6C
    int mSkipPack;                     // +0x70: set by LH_MotionSet::LoadUnshared, which does not share the file
};

} // namespace atn

#endif // ATN_LOADMOTIONSET_H
