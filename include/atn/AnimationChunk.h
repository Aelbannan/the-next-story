#pragma once
#ifndef ATN_ANIMATIONCHUNK_H
#define ATN_ANIMATIONCHUNK_H

#include "atn/ChunkHeader.h"

namespace atn {

// One value of a node over the time, sizeof 0xC (element stride in Motion::CalcNode). The names of the three types are
// in LastWorld_tools.rso, assigned by the four letters of the sections ('anim' and 'anmn'; the curve by elimination).
// Member names without a source in their comment are descriptive.
struct AnimationCurve {
    // Values of mType. Names descriptive; all others have keys with tangents.
    enum {
        TYPE_CONSTANT = 0,
        TYPE_LINEAR = 3,
        TYPE_FRAMES = 4     // one value for each frame
    };
    tns::BE<unsigned short> mUnk00;  // +0x00, never used
    tns::BE<unsigned short> mType;   // +0x02: TYPE_
    tns::BE<unsigned short> mCount;  // +0x04
    tns::BE<unsigned short> mScale;  // +0x06: scale of the quantised values
    tns::OffsetPtr<tns::BE<float>> mValues;         // +0x08: only the first one is a float if the values are quantised
};

// What a motion says about one node.
struct AnimationNodeChunk {
    // Values that the node has curves for, three each.
    enum {
        HAS_TRANSLATION = 0x1,
        HAS_ROTATION = 0x2,
        HAS_SCALE = 0x4,
    };

    // Inlined in ChunkFile::FixAnimationNode and Motion::CalcNode. The name is descriptive. The unsigned index is
    // inferred: with an int one the loop of ChunkFile::FixAnimationNode is optimised, which the game does not show.
    AnimationCurve* GetCurve(unsigned int index) const { return &mCurves[index]; }

    ChunkHeader mHeader;         // +0x00
    tns::OffsetPtr<const char> mName;           // +0x10
    tns::BE<unsigned int> mNameCrc;       // +0x14
    tns::BE<int> mFlags;                  // +0x18
    tns::OffsetPtr<AnimationCurve> mCurves;     // +0x1C: scale, rotation, translation
};

// Content of a motion file, returned by LH_Motion (0x80476884). Only the members used so far are listed.
class AnimationChunk {
public:
    ChunkHeader mHeader;          // +0x00
    tns::BE<float> mLastFrame;             // +0x10
    tns::BE<int> mNodeCount;               // +0x14
    tns::OffsetPtr<tns::OffsetPtr<AnimationNodeChunk>> mNodes;  // +0x18
};

// 0x8047202C, name descriptive: the value at a frame. lastKey keeps the key that was found for the next search.
float CalcCurveValue(const AnimationCurve* curve, short* lastKey, float frame);

// The same without a key to start from. The name is descriptive.
inline float GetCurveValue(const AnimationCurve& curve, float frame) {
    short lastKey = 0;
    return CalcCurveValue(&curve, &lastKey, frame);
}

static_assert(sizeof(AnimationCurve) == 0xC, "layout of the file");
static_assert(sizeof(AnimationNodeChunk) == 0x20, "layout of the file");
static_assert(sizeof(AnimationChunk) == 0x1C, "layout of the file");

}  // namespace atn

#endif  // ATN_ANIMATIONCHUNK_H
