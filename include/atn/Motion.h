#pragma once
#ifndef ATN_MOTION_H
#define ATN_MOTION_H

#include "atn/LH_Motion.h"

namespace atn {

class MotionBuffer;
class AnimationChunk;
struct AnimationNodeChunk;

// One loaded motion of a Model, sizeof 0xC (element stride in 0x80096E94, constructor 0x800A03A0).
class Motion {
public:
    Motion();         // 0x800A03A0

    void LoadRequest(const char* name);  // 0x800A03E4
    // Inlined in Motion::LoadRequest and Event::MotionData::release.
    void Release() {
        mHandle.Release();
        mChunk = 0;
    }
    const char* GetName() const { return mHandle.GetName(); }  // inlined in chr::ControlKnockdown::ControlKnockdown
    // Shares a motion that is already loaded. Inlined in Model::CopyMotion, the name is descriptive.
    void Copy(Motion& other) {
        mHandle = other.mHandle;
        mChunk = other.mChunk;
    }
    int IsLoading();  // 0x800A0448: sets mChunk once the file is loaded
    bool IsLoaded() const { return mChunk != 0; }  // 0x805BA924, name in LastWorld_tools.rso
    float GetLastFrame() const;  // 0x800A08D4, name descriptive

    // Writes what the motion says about one node, by the number of the curve (0x800A05FC, name descriptive) or by the
    // CRC of the name of the node (0x800A0548: 0 if there is none).
    void CalcNode(MotionBuffer* buffer, int curveNo, short* lastFrame, float frame) const;
    // 0x800A0548, name descriptive
    int CalcNodeByCrc(MotionBuffer* buffer, unsigned int nameCrc, short* lastFrame, float frame) const;
    // 0x800A04A0, name descriptive: by the name
    int CalcNodeByName(MotionBuffer* buffer, const char* name, short* lastFrame, float frame) const;
    // 0x800A05AC, name descriptive: number of the curve, -1 if there is none
    int FindNode(unsigned int nameCrc, int firstNo) const;
    // 0x800A0610, name descriptive
    void CalcNode(MotionBuffer* buffer, const AnimationNodeChunk* node, short* lastFrame, float frame) const;

    LH_Motion mHandle;    // +0x00
    AnimationChunk* mChunk;  // +0x08: null until the file is loaded (Model::GetMotion)
};

}  // namespace atn

#endif  // ATN_MOTION_H
