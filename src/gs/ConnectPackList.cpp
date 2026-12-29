#include "MemoryTag.h"
#include "atn/Csv.h"
#include "gs/ScenePoint.h"
#include "std/vector.h"

#include <stdlib.h>

namespace gs {

void ConnectPackList::SetRow(const unsigned short* next, unsigned int count) {
    PackRow(next, count);
}

void ConnectPackList::PackRow(const unsigned short* next, unsigned int count) {
    if (count == 0) {
        return;
    }
    mPointNum = count;

    std::vector<ConnectPack> packs;
    ConnectPack pack;
    for (unsigned int i = 0; i < count; i++) {
        if (i == 0) {
            pack.mLength = 1;
            pack.mNo = next[i];
        } else if (pack.mNo != next[i]) {
            packs.push_back(pack);
            pack.mLength = 1;
            pack.mNo = next[i];
        } else {
            pack.mLength++;
        }
    }
    packs.push_back(pack);

    mCount = packs.size();
    mPacks = new (MEMORY_TAG_3, "", "", 0) ConnectPack[mCount];
    for (unsigned short i = 0; i < mCount; i++) {
        mPacks[i] = packs[i];
    }
}

void ConnectPackList::ReadRow(atn::Csv& csv, int count) {
    if (count == 0) {
        return;
    }
    mPointNum = count;

    std::vector<ConnectPack> packs;
    while (true) {
        const char* cell = csv.GetNextCell();
        if (cell[0] == '\0') {
            break;
        }
        ConnectPack pack;
        pack.mNo = atoi(cell);
        pack.mLength = atoi(csv.GetNextCell());
        packs.push_back(pack);
    }

    mCount = packs.size();
    mPacks = new (MEMORY_TAG_3, "", "", 0) ConnectPack[mCount];
    for (unsigned short i = 0; i < mCount; i++) {
        mPacks[i] = packs[i];
    }
}

void ConnectPackList::Clear() {
    delete[] mPacks;
    mPacks = 0;
    mPointNum = 0;
    mCount = 0;
}

unsigned short ConnectPackList::GetNextNo(unsigned int no) const {
    unsigned short end = 0;
    for (unsigned short i = 0; i < mCount; i++) {
        end += mPacks[i].mLength;
        if (no < end) {
            return mPacks[i].mNo;
        }
    }
    return 0;
}

}  // namespace gs
