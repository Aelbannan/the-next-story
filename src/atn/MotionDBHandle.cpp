#include "atn/MotionDBHandle.h"

#include <string.h>

#include "atn/Crc.h"
#include "atn/MemoryManager.h"
#include "atn/Model.h"
#include "atn/ModelChunk.h"
#include "atn/Motion.h"
#include "std/map.h"

namespace atn {

// The numbers of the curves of a motion for the nodes of a model. Equal lists are stored once. The names of this class
// and of its members are descriptive.
class MotionDB {
public:
    typedef unsigned long long Key;

    // List that several pairs of a model and a motion use, with the number of the pairs.
    typedef std::pair<short*, int> List;
    // Key of the list of a model and a motion, with the number of the handles.
    typedef std::pair<Key, int> Pair;
    struct Result {
        Result(short* curveNos, Key key) : mCurveNos(curveNos), mKey(key) {}

        short* mCurveNos;  // +0x00
        Key mKey;          // +0x08
    };

    static MotionDB& GetInstance() {
        static MotionDB instance;
        return instance;
    }

    Result Load(Model* model, Motion& motion);  // 0x800A130C, name descriptive
    // Inlined in 0x800A0A68 and 0x800A1060.
    void Release(Key key) {
        PairMap::iterator pair = mPairs.find(key);
        if (--pair->second.second <= 0) {
            Key listKey = pair->second.first;
            ListMap::iterator list = mLists.find(listKey);
            if (--list->second.second <= 0) {
                delete[] list->second.first;
                mLists.erase(list);
            }
            mPairs.erase(pair);
        }
    }

private:
    typedef std::map<Key, List> ListMap;
    typedef std::map<Key, Pair> PairMap;

    ListMap mLists;  // +0x00
    PairMap mPairs;  // +0x10
};

void FindCurveNos(short* curveNos, const Model* model, const Motion& motion) {  // 0x800A09D0, name descriptive
    const ModelChunk* chunk = model->mLod[0].mChunk;
    int nodeCount = chunk->mNodeCount;
    const NodeCRCTableEntry* table = chunk->mNodeCRCTable;
    int firstNo = 0;
    for (int i = 0; i < nodeCount; i++) {
        int nodeNo = table[i].mNodeNo;
        if (motion.IsLoaded()) {
            int curveNo = motion.FindNode(table[i].mCrc, firstNo);
            curveNos[nodeNo] = curveNo;
            if (curveNo != -1) {
                firstNo = curveNo;
            }
        } else {
            curveNos[nodeNo] = -1;
        }
    }
}

void MotionDBHandle::Load(Model* model, Motion& motion) {
    if (mKey != 0) {
        MotionDB::GetInstance().Release(mKey);
    }
    MotionDB::Result result = MotionDB::GetInstance().Load(model, motion);
    mCurveNos = result.mCurveNos;
    mKey = result.mKey;
}

void MotionDBHandle::Release() {
    if (mKey != 0) {
        MotionDB::GetInstance().Release(mKey);
    }
    mKey = 0;
    mCurveNos = 0;
}

// Hash of a block of characters (djb2). Inlined in MotionDB::Load, the name is descriptive.
static inline unsigned int GetHash(const char* data, int size) {
    unsigned int hash = 5381;
    for (int i = 0; i < size; i++) {
        hash += (hash << 5) + data[i];
    }
    return hash & 0x7FFFFFFF;
}

MotionDB::Result MotionDB::Load(Model* model, Motion& motion) {
    unsigned int modelCrc = model->GetNameCrc();
    Key key = (Key)motion.mHandle.GetNameCrc() << 32 | modelCrc;
    PairMap::iterator pair = mPairs.find(key);
    if (pair == mPairs.end()) {
        short curveNos[256];
        int nodeCount = model->mLod[0].mChunk->mNodeCount;
        FindCurveNos(curveNos, model, motion);
        int size = nodeCount * sizeof(short);
        unsigned int crc = CalcCrc32Data((const char*)curveNos, size);
        Key listKey = (Key)GetHash((const char*)curveNos, size) << 32 | crc;
        ListMap::iterator list = mLists.find(listKey);
        if (list == mLists.end()) {
            short* copy = new (MEMORY_TAG_6, "", "", 0) short[nodeCount];
            memcpy(copy, curveNos, size);
            mLists[listKey] = std::make_pair(copy, 1);
            mPairs[key] = std::make_pair(listKey, 1);
            return Result(copy, key);
        }
        mPairs[key] = std::make_pair(listKey, 1);
        List& shared = mLists[listKey];
        shared.second++;
        return Result(shared.first, key);
    }
    pair->second.second++;
    return Result(mLists[pair->second.first].first, key);
}

}  // namespace atn
