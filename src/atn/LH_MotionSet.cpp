#include "atn/LH_MotionSet.h"

#include "atn/Csv.h"
#include "atn/LoadMotionSet.h"
#include "atn/Loader.h"
#include "atn/static_string.h"

#include <string.h>

#include "std/vector.h"

namespace atn {

// Line of the text file, the name is descriptive.
struct MotionSetLine {
    int mMotionNo;                    // +0x00
    static_string<0x100, char> mName;  // +0x04
};

MotionSetEntry::~MotionSetEntry() {}

LoadMotionSet::~LoadMotionSet() {}

void LoadMotionSet::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        if (mIsParsed != 0) {
            if (mRefCount == 0) {
                SetState(LoadHandle::STATE_DELETED);
            } else {
                bool ok = true;
                for (unsigned int i = 0; i < mEntries.size(); i++) {
                    if (mEntries[i].mMotion.IsLoading() != 0) {
                        ok = false;
                    }
                }
                if (ok) {
                    mRefHolder.Release();
                    SetState(LoadHandle::STATE_READY);
                }
            }
        } else {
            Parse();
            mIsParsed = 1;
        }
    }
}

void LoadMotionSet::Parse() {
    std::vector<MotionSetLine> lines;
    CsvTab csv(GetBuffer(), GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';') {
            if (strcmp(cell, "MOTION") == 0) {
                MotionSetLine line;
                line.mName = csv.GetNextCell();
                line.mMotionNo = mGetMotionNo(csv.GetNextCell());
                if (line.mMotionNo >= 0) {
                    lines.push_back(line);
                }
            } else if (strcmp(cell, "PACK") == 0) {
                if (mSkipPack == 0) {
                    mRefHolder.Load(csv.GetNextCell(), 0, 0, 1);
                }
            }
        }
    } while (csv.NextLine());
    mEntries.Create(lines.size(), MEMORY_TAG_6);
    for (unsigned int i = 0; i < mEntries.size(); i++) {
        mEntries[i].mMotionNo = lines[i].mMotionNo;
        mEntries[i].mMotion.LoadRequest(lines[i].mName.c_str());
    }
    Clear();
}

void LH_MotionSet::LoadRequest(const char* name) {
    LoadMotionSet* core;
    Release();
    core = Loader::sInstance->Request<LoadMotionSet>(name, 1);
    mCore = core;
    core->mGetMotionNo = mGetMotionNo;
}

void LH_MotionSet::LoadUnshared(const char* name) {
    Release();
    LoadMotionSet* core = Loader::sInstance->Request<LoadMotionSet>(name, 0);
    mCore = core;
    core->mGetMotionNo = mGetMotionNo;
    ((LoadMotionSet*)mCore)->mSkipPack = 1;
}

void LH_MotionSet::LoadMotion(Model& model) {
    if (mCore != 0) {
        ((LoadMotionSet*)mCore)->LoadMotion(model);
    }
}

} // namespace atn
