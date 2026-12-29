#pragma once
#ifndef CHARAFACECONTROL_H
#define CHARAFACECONTROL_H

#include "atn/LH_Binary.h"
#include "atn/ModelNodeVariation.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"

namespace atn {
class Model;
class MotionBuffer;
}  // namespace atn

// sizeof 0x80, constructor 0x8011D24C. Class and nested type names from LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
class CharaFaceControl {
public:
    // sizeof 0x10 (constructor 0x8011EAF8, destructor 0x8011D320).
    struct MotionPart {
        MotionPart() : mMotionId(-1), mWeight(0.0f) {}  // 0x8011EAF8

        int mMotionId;                 // +0x00
        float mWeight;                 // +0x04, weight, multiplied with the blend rate
        atn::SimpleArray<unsigned int> mNodeCrcs;  // +0x08, CRCs of the node names that it moves, empty for all
    };

    // sizeof 0x20 (constructor 0x8011D2E0, destructor 0x8011D394).
    struct MotionSet {
        MotionSet()
            : mFrame(0.0f), mFrameStep(1.0f), mBlendRate(0.0f), mBlendStep(0.1f), mBlendMax(1.0f), mIsActive(false),
              mMoveEyes(true), mMoveHead(true) {}

        // Inlined in CharaFaceControl::UpdateMotionBuffers and four other functions; the name is descriptive.
        bool IsPlaying() const { return mParts.size() != 0 && mIsActive; }

        float mFrame;                         // +0x00, frame of the motions
        float mFrameStep;                     // +0x04, added to mFrame on update
        float mBlendRate;                     // +0x08, blend rate, limited by mBlendMax
        float mBlendStep;                     // +0x0C, added to mBlendRate on update
        float mBlendMax;                      // +0x10, blend rate at the end
        atn::SimpleArray<MotionPart> mParts;  // +0x14
        bool mIsActive;                       // +0x1C, cleared once mBlendRate is 0
        bool mMoveEyes;                       // +0x1D, moves the nodes eye_L and eye_R
        bool mMoveHead;                       // +0x1E, moves the nodes neck and head
        bool mMoveHair;                       // +0x1F, moves the hair; not set by the constructor
    };

    CharaFaceControl();
    ~CharaFaceControl() {}

    void Initialize(atn::Model* model);                         // 0x8011D424, sets mModel and its motion callback
    void UpdateMotionBuffers(atn::MotionBuffer* buffers, int count);  // 0x8011D844, name descriptive, motion callback
    // 0x8011E200, name descriptive, a rate below 0 takes the one of the motion set. The second parameter is not used.
    void ApplyMotionSet(MotionSet& set, const atn::SimpleVector<atn::ModelNodeVariation>& variations, float rate);
    // 0x8011EDE0, name in LastWorld_tools.rso, assigned by its use: ends the motion, at once if fade is false
    void ClearMotion(bool fade);

    // The names are in LastWorld_tools.rso, the parameter types too.
    void SetMotion(int motionNo, bool eyes, bool neck, bool hair, float maxBlend, float blend);          // 0x8011E81C
    // 0x8011EB18
    void SetMotionParts(const atn::SimpleArray<MotionPart>& parts, bool eyes, bool neck, float maxBlend, float blend);
    void StartBlink(float rate, float b, float frames, float fadeIn, float fadeOut);                     // 0x8011EE58
    void SetNodeVariationList(const atn::SimpleVector<atn::ModelNodeVariation>& list) {
        mNodeVariationList[mActiveSet] = list;
    }

    atn::Model* mModel;        // +0x00
    MotionSet mMotionSets[2];  // +0x04
    atn::SimpleVector<atn::ModelNodeVariation> mNodeVariationList[2];  // +0x44
    int mActiveSet;            // +0x5C, index of the active motion set (0 or 1)
    // The time of a blink, set by CharaFaceControl::StartBlink; the constructor sets only +0x60.
    float mBlinkFrame;         // +0x60, runs down from mBlinkTotalFrame, below 0 if there is none
    float mBlinkOpenFrame;     // +0x64, frames at the end in which the eyes open again
    float mBlinkCloseFrame;    // +0x68, frames at the beginning in which the eyes close
    float mBlinkTotalFrame;    // +0x6C
    float mBlinkRate;          // +0x70
    float mUnk74;              // +0x74, never read
    unsigned char mHoldBlink;  // +0x78, the eyes stay closed between the two movements
    float mHeadWeight;         // +0x7C, weight of the nodes neck and head
};

// File with an expression of a face, sizeof 0x1C (allocated in Event::DialogHead::LoadFace).
// Class and method names from LastWorld_tools.rso.
class CharaFaceData {
public:
    void LoadRequest(const char* name);  // 0x8011EEA0
    int IsLoading();                     // 0x8011EF14, also reads the file

    const atn::SimpleArray<CharaFaceControl::MotionPart>& GetMotionParts() const { return mMotionParts; }
    const atn::SimpleVector<atn::ModelNodeVariation>& GetNodeVariationList() const { return mNodeVariations; }

private:
    atn::LH_Binary mFile;                                             // +0x00
    atn::SimpleArray<CharaFaceControl::MotionPart> mMotionParts;      // +0x08
    atn::SimpleVector<atn::ModelNodeVariation> mNodeVariations;       // +0x10
};

#endif  // CHARAFACECONTROL_H
