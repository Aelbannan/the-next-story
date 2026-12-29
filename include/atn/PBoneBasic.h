#pragma once
#ifndef ATN_PBONEBASIC_H
#define ATN_PBONEBASIC_H

#include "atn/PBoneInterface.h"
#include "std/basic_string.h"

namespace atn {

// Bone that hangs from its parent and is pulled down by gravity. sizeof 0x78 (allocation in Model::AddPBone, type 0),
// constructor 0x800A787C, primary vtable 0x80778C10. The names of the methods are descriptive, except SetMindows.
class PBoneBasic : public PBoneInterface {
public:
    PBoneBasic();
    virtual ~PBoneBasic();                          // slot 0, 0x800A78E0
    virtual void ResetLength();                     // slot 1, 0x800A794C: measures mLength, then calls slot 3
    virtual void Update();                          // slot 2, 0x800A7ACC
    virtual void ResetDirection();                  // slot 3, 0x800A8468
    virtual void DebugDraw();                       // slot 4, 0x800A8740: draws the axes of the bone
    virtual int Load(Model* model, CsvTab& csv);    // slot 5, 0x800A85CC
    virtual void SetEnabled(int enabled);           // slot 6, 0x800A8FE8
    virtual int IsEnabled();                        // slot 7, 0x800A8FE0
    virtual void SetForce(Vector3& force);    // slot 8, 0x800A873C, empty
    virtual void SetMindows(MindowsFolder* folder);  // slot 9, 0x800A8A80
    virtual const char* GetName();                  // slot 10, 0x800A8FC4
    virtual void UpdateForce();                     // slot 11, 0x800A81F8

protected:
    int mEnabled;             // +0x04: 1, debug menu "Enable"
    Vector3 mLastPosition;    // +0x08: position of the child node after the last update
    Vector3 mDirection;       // +0x14
    Vector3 mVelocity;        // +0x20: added to mDirection by Update
    Vector3 mForce;           // +0x2C
    int mNodeNo;              // +0x38
    int mChildNodeNo;         // +0x3C
    int mUnk40;               // +0x40: third number of the csv line, never read
    Vector3 mMinAngle;        // +0x44: radians, x is not used; debug menu "Y LIMIT" and "Z LIMIT"
    Vector3 mMaxAngle;        // +0x50
    float mLength;            // +0x5C: distance of the two nodes
    float mWeight;            // +0x60: debug menu "WAIT", multiplies gravity
    Model* mModel;            // +0x64
    int mDebugDisp;           // +0x68: debug menu "DebugDisp"
    std::basic_string<char> mName;  // +0x6C: name of the node
};

}  // namespace atn

#endif  // ATN_PBONEBASIC_H
