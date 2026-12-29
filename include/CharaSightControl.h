#pragma once
#ifndef CHARASIGHTCONTROL_H
#define CHARASIGHTCONTROL_H

#include "atn/Matrix3x4.h"
#include "atn/Vector3.h"

class CharaTask;

namespace atn {
class MindowsFolder;
class ModelBase;
class NodeChunk;
}

// sizeof 0x7C, constructor 0x8012980C. Member names are the labels of the debug
// folder "Sight" that shows them (type, offset, speed, eyeType, eyeOffset, eyeSpeed).
class CharaSightControl {
public:
    // Values of mEyeType, the debug value "eyeType". Names descriptive, from the functions that set them.
    enum { EYE_TYPE_NONE = 0, EYE_TYPE_MATRIX = 1, EYE_TYPE_POSITION = 2, EYE_TYPE_ROTATION = 3 };
    // Values of mType: what the character looks at. Names descriptive, from what each value does.
    enum { TYPE_NONE = 0, TYPE_NODE = 1, TYPE_POSITION = 2, TYPE_ROTATION = 3 };
    CharaSightControl();
    ~CharaSightControl();

    // The names SetEyeTargetPoint and ClearEyeTarget are in LastWorld_tools.rso; the other names are descriptive.
    void Init(CharaTask* owner);  // 0x801298EC, name descriptive
    // Each stores what the head looks at: TYPE_POSITION, TYPE_ROTATION,
    // TYPE_NODE (a node of a model or, without a name, the model) and TYPE_NONE.
    void SetTargetPosition(const atn::Vector3& position, float speed);  // 0x80129930, name descriptive
    void SetTargetRotation(const atn::Vector3& rotation, float speed);  // 0x80129954, name descriptive
    // 0x80129978, name descriptive
    void SetTargetNode(atn::ModelBase* model, const char* node, const atn::Vector3& offset, float speed);
    void ClearTarget(float speed);  // 0x80129A48, name descriptive
    void Update();  // 0x80129A6C, name descriptive: per-frame update
    int TurnNode(atn::Matrix3x4* matrix, const atn::NodeChunk& node);  // 0x8012A288, name descriptive
    // The same for the eyes: EYE_TYPE_ROTATION, POSITION, MATRIX and NONE. The first one sets mSpeed and not mEyeSpeed.
    void SetEyeRotation(const atn::Vector3& rotation, float speed);  // 0x8012ABD0, name descriptive
    void SetEyeTargetPoint(const atn::Vector3& position, float speed);  // 0x8012ABF4, or 0x8012ABD0 has this name
    // 0x8012AC18, name descriptive
    void SetEyeNode(const atn::Matrix3x4* matrix, const atn::Vector3& offset, float speed);
    void ClearEyeTarget(float speed);                                 // 0x8012AC40
    static void OnChangeMindows(void* listener, void* value);  // 0x8012AC64, name descriptive
    void SetMindows(atn::MindowsFolder* folder);  // 0x8012AD20, name descriptive

    CharaTask* mOwner;        // +0x00
    int mType;                // +0x04
    const atn::Matrix3x4* mTargetMtx;  // +0x08, what TYPE_NODE looks at
    atn::Vector3 mOffset;     // +0x0C, position, rotation or offset from the node, see mType
    atn::Vector3 mRotation;   // +0x18
    void SetMaxAngle(const atn::Vector3& limit) { mMaxAngle = limit; }  // inlined in 0x8045FE70, name descriptive
    atn::Vector3 mMaxAngle;       // +0x24, 36 and 45 degrees
    int mNeckNodeNo;              // +0x30, node index found by name
    unsigned char mIsHeadTurned;  // +0x34, the head is turned to the target
    unsigned char mIsEyeTurned;   // +0x35, the eyes are turned to the target
    short mTurnNodeNum;           // +0x36, initially 1
    float mSpeed;                 // +0x38
    float mHeadRate;              // +0x3C, share of the head in the turn
    float mNeckRate;              // +0x40, share of the neck
    float mSpine1Rate;            // +0x44, share of the first spine node
    float mSpineRate;             // +0x48, share of the second spine node
    int mEyeType;                 // +0x4C
    const atn::Matrix3x4* mEyeTargetMtx;  // +0x50, what EYE_TYPE_MATRIX looks at
    atn::Vector3 mEyeOffset;        // +0x54, the same for mEyeType
    atn::Vector3 mEyeRotations[2];  // +0x60, indexed
    float mEyeSpeed;                // +0x78
};

#endif  // CHARASIGHTCONTROL_H
