#pragma once
#ifndef ATN_LIPSYNCCONTROL_H
#define ATN_LIPSYNCCONTROL_H

#include "atn/SimpleArray.h"

namespace atn {

class Model;

// Read by LipSyncControl's update (0x8007A7BC): a counted array of 8-byte keys, one per time step. sizeof 0x0C.
// Member names without a source in their comment are descriptive.
class LipSyncData {
public:
    struct Param {
        Param() : mVowel(5), mWeight(0.0f) {}  // 0x8007A748

        // +0x00, number of the vowel, index into LipSyncControl::mBlendSpeeds; also passed to its callback
        int mVowel;
        float mWeight;  // +0x04
    };

    LipSyncData() : mUnk08(30) {}  // inlined in GameVoice::Voice::Voice

    // 0x8007A530: reads the table. Name from LastWorld_tools.rso.
    void Analyze(const char* data, unsigned int size);

    SimpleArray<Param> mParams;  // +0x00
    int mUnk08;                  // +0x08, first number of the table, 30 at first; never read
};

// sizeof 0x34, constructor 0x8007A75C. Name from LastWorld_tools.rso (SetData(const LipSyncData*)).
// Member names without a source in their comment are descriptive.
class LipSyncControl {
public:
    LipSyncControl();
    void Update(Model* model);  // 0x8007A7BC, name descriptive: moves the key position on and sets the motions

    // Inlined in GameVoice::Execute.
    void SetData(const LipSyncData* data) {
        mData = data;
        mPosition = 0.0f;
    }
    // Inlined in GameVoice::Voice::Voice, the name is descriptive.
    const LipSyncData* GetData() const { return mData; }
    // Inlined in GameVoice::Execute, the name is descriptive.
    bool IsEnd() const { return mData != 0 ? mPosition >= mData->mParams.size() : true; }

    const LipSyncData* mData;    // +0x00
    float mPosition;             // +0x04, current key position, advanced by mStep
    float mStep;                 // +0x08
    float mWeightScale;          // +0x0C, scales Param::mWeight
    float mLookAhead;            // +0x10, added to mPosition when choosing the key
    float mBlendSpeeds[6];       // +0x14, indexed by Param::mVowel
    float mMaxChange;            // +0x2C, largest change per update
    int (*mGetMotionId)(int index);  // +0x30, turns Param::mVowel into a motion id
};

}  // namespace atn

#endif  // ATN_LIPSYNCCONTROL_H
