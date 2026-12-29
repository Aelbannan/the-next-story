#pragma once
#ifndef ATN_MOTIONDBHANDLE_H
#define ATN_MOTIONDBHANDLE_H

namespace atn {

class Model;
class Motion;

// sizeof 0x10 (element stride in Model::CreateMotionBuffers). The name is from the RSO.
// Member names without a source in their comment are descriptive.
class MotionDBHandle {
public:
    MotionDBHandle() : mKey(0), mCurveNos(0) {}  // 0x80097BF4
    ~MotionDBHandle() { Release(); }            // 0x80097180

    void Load(Model* model, Motion& motion);         // 0x800A0A68, name descriptive: fills it for the motion
    void Release();                                  // 0x800A1060, name descriptive: releases it

    unsigned long long mKey;  // +0x00
    short* mCurveNos;           // +0x08: number of the curve for each node, negative if there is none
};

}  // namespace atn

#endif  // ATN_MOTIONDBHANDLE_H
