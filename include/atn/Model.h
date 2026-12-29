#pragma once
#ifndef ATN_MODEL_H
#define ATN_MODEL_H

#include "atn/ModelBase.h"
#include "atn/Motion.h"
#include "atn/MotionBuffer.h"
#include "atn/MotionDBHandle.h"
#include "atn/PBoneInterface.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"
#include <string.h>
#include "boost/function.h"

namespace atn {

// Model with motions, sizeof 0x3D0 (allocated in Event::ModelData::load and at 0x803C3894).
// Vtable 0x80778888, constructor 0x80096E94, destructor 0x800971D4.
// Member names without a source in their comment are descriptive.
class Model : public ModelBase {
public:
    typedef boost::function<void(MotionBuffer*, int)> MotionCallback;

    // sizeof 0x12: allocated per node and cleared by the constructor (0x800979E8).
    class MotionNodeLastFrame {
    public:
        MotionNodeLastFrame() { memset(mLastFrames, 0, sizeof(mLastFrames)); }

        short mLastFrames[9];  // +0x00: last key of the curves: scale, rotation and translation, x, y and z each
    };

    // Playback state of one motion slot, sizeof 0x30.
    class MotionSet {
    public:
        int mMotionNo;        // +0x00: -1 if empty
        Motion* mMotion;      // +0x04
        float mFrame;         // +0x08
        float mSpeed;         // +0x0C
        float mBlend;         // +0x10: grows by mBlendSpeed up to mBlendMax (0x80098698)
        float mBlendSpeed;    // +0x14
        bool mLoop;           // +0x18
        bool mMovesEyes;      // +0x19: the motion moves the eyes too; not set by the constructor
        float mBlendMax;      // +0x1C
        float mWeight;        // +0x20: 1
        Motion* mPrevMotion;  // +0x24
        float mPrevFrame;     // +0x28
        float mPrevBlend;     // +0x2C: saved by Model::SetMotion
    };

    Model(unsigned int attributes = 8, unsigned int motionNum = 32);
    virtual ~Model();        // slot 0, 0x800971D4
    virtual int IsLoadingMotion();  // slot 6, 0x80097B74
    virtual void CreateMotionBuffers();  // slot 7, 0x800977F0
    static void CreateSharedBuffers();  // inlined in the constructor, descriptive
    // Inlined in Model::CreateMotionBuffers. Name in LastWorld_tools.rso, where the motion viewer calls it for loaded
    // motions; assigned by that use.
    void CreateMotionBufferMaps();

    int UpdateMotion(int step);  // 0x80097E80: calculates the motion buffers; 0 does not move the motions on
    // Calculates the node matrices from mMotionBuffers. Weak at 0x8000D430, the name is in LastWorld_tools.rso.
    void CalcMatrixStack(NodeCallback callback) { ModelBase::CalcMatrixStack(mMotionBuffers.GetData(), callback); }

    void LoadMotion(int motionNo, const char* name);  // 0x80097A88
    void ReleaseMotion(int motionNo);                 // 0x80097A20, name descriptive: releases it
    void CopyMotion(int motionNo, Motion& motion);    // 0x80097A9C: shares a motion that is already loaded
    int GetMotionMax() const { return mMotions.size(); }  // size of mMotions, signed at 0x80097B34; name descriptive
    int GetMotionNum() const;                         // 0x80097B34: number of loaded motions
    // 0x80097D9C, name descriptive: copies the motion buffers of equal nodes
    void CopyMotionBuffers(const Model* model);
    void AdvanceMotion();                             // 0x80098698, name descriptive: only moves the motions on
    // 0x80098C90, name descriptive: calculates a node and what hangs from it
    void UpdateMotionNode(int nodeNo, int siblings, int overwrite, const ModelChunk* chunk, MotionSet* set,
                          const int* remap);
    // 0x80098DD8, name descriptive: motion of the upper body, mMotionSets[3]
    void UpdateUpperBodyMotion(int step);
    // 0x800991D0, name descriptive: motions of single nodes, the last two sets
    void UpdateNodeMotions(int step);
    // 0x80099E9C, name descriptive: multiplies the height of a node, but not in the motions whose file name begins
    // with motionName
    void SetHipsScale(const char* nodeName, float scale, const char* motionName);

    void AddPBone(CsvTab& csv);                       // 0x800973C0, name descriptive
    void ResetPBones();                               // 0x80097510, name descriptive
    void UpdatePBones();                              // 0x8009757C, name descriptive: moves the bones
    void SetPBoneForce(Vector3& direction, float max, float min, int time);  // 0x80097750
    // 0x80097C08: starts a motion in one of the sets at its first frame; blend is the weight that it begins with.
    void SetMotion(int set, int motionNo, float blend, int loop, int force, float blendSpeed, int movesEyes);
    void ClearMotion(int set, float blend);           // 0x80097CCC
    const Motion* GetMotion(int motionNo) const;      // 0x80097D40, 0 if the motion is not loaded
    // These two are inlined, the names are descriptive.
    float GetMotionLength(int motionNo) const {
        const Motion* motion = GetMotion(motionNo);
        return motion != 0 ? motion->GetLastFrame() : 30.0f;
    }
    void PlayMotion(int motionNo, int loop, float speed) {
        SetActiveSetNum(1);
        SetMotionWeight(0, 1.0f);
        SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
        SetMotionSpeed(0, speed);
    }
    float GetMotionEndFrame(int set) const;           // 0x80097D7C

    // weak at 0x8031F2A4, name descriptive
    void SetMotionCallback(MotionCallback callback) { mMotionCallback = callback; }
    // inlined in CharaFaceControl::Initialize
    void SetMotionBufferCallback(const MotionCallback& callback) { mMotionBufferCallback = callback; }

    int GetMotionNo(int set) const { return mMotionSets[set].mMotionNo; }  // 0x80139F2C
    MotionBuffer* GetMotionBuffers() { return &mMotionBuffers[0]; }  // 0x80147A00, the name is descriptive
    float GetMotionBlendMax(int set) const { return mMotionSets[set].mBlendMax; }  // inlined in 0x8007A7BC, descriptive
    bool IsMotionLoop(int set) const { return mMotionSets[set].mLoop; }    // inlined in 0x803F0764, descriptive name
    float GetMotionFrame(int set) const { return mMotionSets[set].mFrame; }
    void SetMotionFrame(int set, float frame) { mMotionSets[set].mFrame = frame; }
    // Has the motion reached its end; a loop never gets to the last frame.
    // Inlined in CharaTask::IsControlEnd, the name is descriptive.
    bool IsMotionEnd(int set) const {
        if (!mMotionSets[set].mLoop) {
            return GetMotionFrame(set) >= GetMotionEndFrame(set);
        }
        return GetMotionFrame(set) >= GetMotionEndFrame(set) - GetMotionSpeed(set);
    }
    void SetActiveSetNum(int num) { mActiveSetNum = num; }                 // 0x80139F24, name descriptive
    int GetActiveSetNum() const { return mActiveSetNum; }                  // 0x8013C3DC, name descriptive
    float GetMotionWeight(int set) const { return mMotionSets[set].mWeight; }  // 0x8013C3E4, name descriptive
    void SetMotionWeight(int set, float weight) { mMotionSets[set].mWeight = weight; }  // 0x8013C554, name descriptive
    float GetMotionSpeed(int set) const { return mMotionSets[set].mSpeed; }
    void SetMotionSpeed(int set, float motionSpeed) { mMotionSets[set].mSpeed = motionSpeed; }  // 0x80139F3C
    void SetMotionBlend(int set, float blend) { mMotionSets[set].mBlend = blend; }              // 0x80339F5C

    SimpleArray<MotionNodeLastFrame> mNodeLastFrames; // +0x214
    SimpleArray<MotionBuffer> mMotionBuffers;         // +0x21C
    SimpleArray<Motion> mMotions;                     // +0x224
    MotionSet mMotionSets[6];                         // +0x22C
    int mActiveSetNum;                                // +0x34C: 1, number of leading sets that are updated
    float GetModelMotionSpeed() const { return mMotionSpeed; }  // inlined in CharaTask::MoveLockOn
    float mMotionSpeed;                               // +0x350: 1, multiplies the frame step (Model::AdvanceMotion)
    SimpleArray<MotionDBHandle> mMotionDBHandles;     // +0x354
    MotionCallback mMotionCallback;                   // +0x35C: called by Model::UpdateMotion
    MotionCallback mMotionBufferCallback;             // +0x370: called by Model::UpdateNodeMotions
    // Inlined in Event::ActionActorSetting::SetPBonesEnabled; the name is descriptive.
    const static_vector<PBoneInterface*, 8>& GetPBones() const { return mPBones; }
    static_vector<PBoneInterface*, 8> mPBones;        // +0x384
    Vector3 mPBoneForceDir;                           // +0x3A8: normalised (Model::SetPBoneForce)
    float mPBoneForceMax;                             // +0x3B4: second argument of Model::SetPBoneForce
    float mPBoneForceMin;                             // +0x3B8: third argument of Model::SetPBoneForce
    int mPBoneForceTime;                              // +0x3BC: fourth argument of Model::SetPBoneForce
    int mHipsNodeNo;                                  // +0x3C0: -1 if none (Model::SetHipsScale)
    float mHipsScale;                                 // +0x3C4: factor for its height
    static_string<8, char> mHipsMotionName;           // +0x3C8: third argument of Model::SetHipsScale
};

// Blends two poses, the second one with the given weight.
// 0x80098948, name descriptive
void BlendMotionBuffer(MotionBuffer* out, unsigned int count, const MotionBuffer* a, const MotionBuffer* b, float rate);
// Fills what the motion has not set from the node of the model file.
void CompleteMotionBuffer(MotionBuffer* buffer, const NodeChunk* node);  // 0x80099010, name descriptive

}  // namespace atn

#endif  // ATN_MODEL_H
