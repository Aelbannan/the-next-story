#include "CharaFaceControl.h"

#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/ModelChunk.h"
#include "atn/Motion.h"
#include "atn/MotionBuffer.h"
#include "atn/NodeChunk.h"
#include "atn/Quaternion.h"
#include "atn/RenderConfig.h"
#include "atn/StringUtil.h"
#include "atn/static_vector.h"
#include "boost/bind.hpp"
#include "db/MapTable.h"
#include "std/vector.h"

#include <float.h>
#include <math.h>
#include <string.h>

CharaFaceControl::CharaFaceControl() : mModel(0), mActiveSet(0), mBlinkFrame(-1.0f), mHoldBlink(0), mHeadWeight(1.0f) {}

void CharaFaceControl::Initialize(atn::Model* model) {
    mModel = model;
    mModel->SetMotionBufferCallback(boost::bind(&CharaFaceControl::UpdateMotionBuffers, this, _1, _2));
}

void CharaFaceControl::UpdateMotionBuffers(atn::MotionBuffer* buffers, int count) {
    ApplyMotionSet(mMotionSets[mActiveSet == 0], mNodeVariationList[mActiveSet == 0], -1.0f);
    ApplyMotionSet(mMotionSets[mActiveSet], mNodeVariationList[mActiveSet], -1.0f);
    if (mMotionSets[mActiveSet == 0].IsPlaying() && fabsf(mMotionSets[mActiveSet].mBlendRate - 1.0f) < FLT_EPSILON) {
        mMotionSets[mActiveSet == 0].mIsActive = false;
    }
    if (mBlinkFrame >= 0.0f) {
        float rate;
        if (mBlinkFrame <= mBlinkOpenFrame) {
            rate = mBlinkRate * (mBlinkFrame / mBlinkOpenFrame);
        } else {
            rate = mBlinkRate * ((mBlinkTotalFrame - mBlinkFrame) / mBlinkCloseFrame);
        }
        if (mHoldBlink && mBlinkFrame <= mBlinkTotalFrame - mBlinkCloseFrame && mBlinkFrame >= mBlinkOpenFrame) {
            rate = mBlinkRate;
        }
        if (rate > 0.0001f) {
            ApplyMotionSet(mMotionSets[mActiveSet], mNodeVariationList[mActiveSet], rate);
        }
        mBlinkFrame -= atn::RenderConfig::instance_->GetFrameStep();
    }

    if (mNodeVariationList[mActiveSet == 0].size() == 0 && mNodeVariationList[mActiveSet].size() == 0) {
        return;
    }
    const atn::ModelChunk* chunk = mModel->GetChunk();
    atn::static_vector<atn::ModelNodeVariation, 32> variations;
    for (unsigned int i = 0; i < mNodeVariationList[mActiveSet == 0].size(); i++) {
        atn::ModelNodeVariation variation = mNodeVariationList[mActiveSet == 0][i];
        variation.mTranslation *= mMotionSets[mActiveSet == 0].mBlendRate;
        variation.mRotation *= mMotionSets[mActiveSet == 0].mBlendRate;
        variation.mScale =
            Lerp(atn::Vector3(1.0f, 1.0f, 1.0f), variation.mScale, mMotionSets[mActiveSet == 0].mBlendRate);
        variations.push_back(variation);
    }
    for (unsigned int i = 0; i < mNodeVariationList[mActiveSet].size(); i++) {
        atn::ModelNodeVariation variation = mNodeVariationList[mActiveSet][i];
        bool found = false;
        for (unsigned int j = 0; j < variations.size(); j++) {
            if (variations[j].mNameCrc == mNodeVariationList[mActiveSet][i].mNameCrc) {
                variation.mTranslation =
                    Lerp(variations[j].mTranslation, variation.mTranslation, mMotionSets[mActiveSet].mBlendRate);
                variation.mRotation =
                    Lerp(variations[j].mRotation, variation.mRotation, mMotionSets[mActiveSet].mBlendRate);
                variation.mScale = Lerp(variations[j].mScale, variation.mScale, mMotionSets[mActiveSet].mBlendRate);
                variations[j] = variation;
                found = true;
                break;
            }
        }
        if (!found) {
            variation.mTranslation *= mMotionSets[mActiveSet].mBlendRate;
            variation.mRotation *= mMotionSets[mActiveSet].mBlendRate;
            variation.mScale =
                Lerp(atn::Vector3(1.0f, 1.0f, 1.0f), variation.mScale, mMotionSets[mActiveSet].mBlendRate);
            variations.push_back(variation);
        }
    }
    for (int i = 0; i < chunk->mNodeCount; i++) {
        const atn::NodeChunk* node = chunk->mNodes[i];
        int nodeNo = node->mNodeNo;
        for (unsigned int j = 0; j < variations.size(); j++) {
            if (node->mNameCrc == variations[j].mNameCrc) {
                buffers[nodeNo].mFlags = 0;
                CompleteMotionBuffer(&buffers[nodeNo], node);
                buffers[nodeNo].mTranslation += variations[j].mTranslation;
                buffers[nodeNo].mRotation.Rotate(variations[j].mRotation);
                buffers[nodeNo].mScale *= variations[j].mScale;
                break;
            }
        }
    }
}

void CharaFaceControl::ApplyMotionSet(MotionSet& set, const atn::SimpleVector<atn::ModelNodeVariation>& variations,
                                      float rate) {
    if (!set.IsPlaying()) {
        return;
    }
    bool isBlink = rate >= 0.0f;
    if (!isBlink) {
        set.mBlendRate = MAX(0.0f, MIN(set.mBlendMax, set.mBlendRate + set.mBlendStep));
    }
    atn::MotionBuffer* buffers = mModel->mMotionBuffers.GetData();
    atn::MotionBuffer buffer;
    const atn::ModelChunk* chunk = mModel->GetChunk();
    unsigned int head = atn::crc32("head");
    unsigned int neck = atn::crc32("neck");
    unsigned int leftEye = atn::crc32("eye_L");
    unsigned int rightEye = atn::crc32("eye_R");
    unsigned int leftEyelid = atn::crc32("eyelib_L");
    unsigned int rightEyelid = atn::crc32("eyelib_R");
    unsigned int leftLowerEyelid = atn::crc32("lowereyelib_L");
    unsigned int rightLowerEyelid = atn::crc32("lowereyelib_R");
    unsigned int hairBack = atn::crc32("hair_b");
    unsigned int hairBack1 = atn::crc32("hair_b1");
    unsigned int hairBack2 = atn::crc32("hair_b2");
    unsigned int hairBackLong = atn::crc32("hair_b_long");
    unsigned int hairFront = atn::crc32("hair_f");
    unsigned int hairFront1 = atn::crc32("hair_f1");
    unsigned int hairLeft = atn::crc32("hair_l");
    unsigned int hairLeftEnd = atn::crc32("hair_l_end");
    unsigned int hairRight = atn::crc32("hair_r");
    unsigned int hairRightEnd = atn::crc32("hair_r_end");
    for (unsigned int i = 0; i < set.mParts.size(); i++) {
        const MotionPart& part = set.mParts[i];
        // Blinking uses the motion after the one of the expression.
        const atn::Motion* motion = mModel->GetMotion(part.mMotionId + isBlink);
        if (motion == 0) {
            continue;
        }
        float blend;
        if (rate > 0.0f) {
            blend = rate * part.mWeight;
        } else {
            blend = set.mBlendRate * part.mWeight;
        }
        bool isFull = fabsf(blend - 1.0f) < FLT_EPSILON && mHeadWeight >= 0.999f;
        for (int j = 0; j < chunk->mNodeCount; j++) {
            const atn::NodeChunk* node = chunk->mNodes[j];
            int nodeNo = node->mNodeNo;
            if (rate > 0.0f && node->mNameCrc != leftEyelid && node->mNameCrc != rightEyelid &&
                node->mNameCrc != leftLowerEyelid && node->mNameCrc != rightLowerEyelid) {
                continue;
            }
            if (!set.mMoveEyes && (node->mNameCrc == leftEye || node->mNameCrc == rightEye)) {
                continue;
            }
            if (!set.mMoveHead && (node->mNameCrc == neck || node->mNameCrc == head)) {
                continue;
            }
            if (!set.mMoveHair &&
                (node->mNameCrc == hairBack || node->mNameCrc == hairBack1 || node->mNameCrc == hairBack2 ||
                 node->mNameCrc == hairBackLong || node->mNameCrc == hairFront || node->mNameCrc == hairFront1 ||
                 node->mNameCrc == hairLeft || node->mNameCrc == hairLeftEnd || node->mNameCrc == hairRight ||
                 node->mNameCrc == hairRightEnd)) {
                continue;
            }
            if (part.mNodeCrcs.size() != 0) {
                bool found = false;
                for (unsigned int k = 0; k < part.mNodeCrcs.size(); k++) {
                    if (node->mNameCrc == part.mNodeCrcs[k]) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    continue;
                }
            }
            static short lastFrame[9];
            memset(lastFrame, 0, sizeof(lastFrame));
            buffer.mFlags = 0;
            if (isFull) {
                if (!motion->CalcNodeByCrc(&buffers[nodeNo], node->mNameCrc, lastFrame, set.mFrame)) {
                    if (node->mNameCrc == neck || node->mNameCrc == head) {
                        CompleteMotionBuffer(&buffers[nodeNo], node);
                        CompleteMotionBuffer(&buffer, node);
                        BlendMotionBuffer(&buffers[nodeNo], 1, &buffers[nodeNo], &buffer, blend);
                    }
                }
            } else {
                bool isHead = node->mNameCrc == neck || node->mNameCrc == head;
                float nodeBlend = isHead ? blend * mHeadWeight : blend;
                if (motion->CalcNodeByCrc(&buffer, node->mNameCrc, lastFrame, set.mFrame)) {
                    CompleteMotionBuffer(&buffers[nodeNo], node);
                    CompleteMotionBuffer(&buffer, node);
                    BlendMotionBuffer(&buffers[nodeNo], 1, &buffers[nodeNo], &buffer, nodeBlend);
                } else if (node->mNameCrc == neck || node->mNameCrc == head) {
                    CompleteMotionBuffer(&buffers[nodeNo], node);
                    CompleteMotionBuffer(&buffer, node);
                    BlendMotionBuffer(&buffers[nodeNo], 1, &buffers[nodeNo], &buffer, nodeBlend);
                }
            }
        }
    }
    if (!isBlink) {
        set.mFrame += set.mFrameStep;
    }
    if (set.mBlendRate <= 0.0f) {
        set.mIsActive = false;
    }
}

void CharaFaceControl::SetMotion(int motionNo, bool eyes, bool neck, bool hair, float maxBlend, float blend) {
    if (mMotionSets[mActiveSet].IsPlaying()) {
        if (motionNo == mMotionSets[mActiveSet].mParts[0].mMotionId) {
            return;
        }
        mMotionSets[mActiveSet].mBlendStep = 0.0f;
        mActiveSet = mActiveSet == 0;
    }
    MotionPart part;
    part.mMotionId = motionNo;
    part.mWeight = 1.0f;
    mMotionSets[mActiveSet].mParts.Create(1, MEMORY_TAG_1);
    mMotionSets[mActiveSet].mParts[0] = part;
    mMotionSets[mActiveSet].mFrame = 0.0f;
    mMotionSets[mActiveSet].mFrameStep = 1.0f;
    mMotionSets[mActiveSet].mBlendRate = blend;
    mMotionSets[mActiveSet].mBlendStep = 0.1f;
    mMotionSets[mActiveSet].mBlendMax = maxBlend;
    mMotionSets[mActiveSet].mIsActive = true;
    mMotionSets[mActiveSet].mMoveEyes = eyes;
    mMotionSets[mActiveSet].mMoveHead = neck;
    mMotionSets[mActiveSet].mMoveHair = hair;
    mNodeVariationList[mActiveSet].clear();
}

void CharaFaceControl::SetMotionParts(const atn::SimpleArray<MotionPart>& parts, bool eyes, bool neck, float maxBlend,
                                      float blend) {
    if (mMotionSets[mActiveSet].IsPlaying()) {
        if (mMotionSets[mActiveSet].mParts[0].mMotionId == parts[0].mMotionId) {
            return;
        }
        mMotionSets[mActiveSet].mBlendStep = 0.0f;
        mActiveSet = mActiveSet == 0;
    }
    mMotionSets[mActiveSet].mParts = parts;
    mMotionSets[mActiveSet].mFrame = 0.0f;
    mMotionSets[mActiveSet].mFrameStep = 1.0f;
    mMotionSets[mActiveSet].mBlendRate = blend;
    mMotionSets[mActiveSet].mBlendStep = 0.1f;
    mMotionSets[mActiveSet].mBlendMax = maxBlend;
    mMotionSets[mActiveSet].mIsActive = true;
    mMotionSets[mActiveSet].mMoveEyes = eyes;
    mMotionSets[mActiveSet].mMoveHead = neck;
    // BUG: mMoveHair keeps its old value.
    mNodeVariationList[mActiveSet].clear();
}

void CharaFaceControl::ClearMotion(bool fade) {
    if (fade) {
        if (mMotionSets[mActiveSet].IsPlaying()) {
            mMotionSets[mActiveSet].mBlendStep = -0.1f;
        }
    } else {
        mMotionSets[mActiveSet == 0].mIsActive = false;
        mMotionSets[mActiveSet].mIsActive = false;
    }
}

void CharaFaceControl::StartBlink(float rate, float b, float frames, float fadeIn, float fadeOut) {
    mBlinkRate = rate;
    mUnk74 = b;
    mBlinkOpenFrame = fadeOut;
    mBlinkCloseFrame = fadeIn;
    if (fabsf(frames) < FLT_EPSILON) {
        mBlinkTotalFrame = mBlinkOpenFrame + mBlinkCloseFrame;
    } else {
        mBlinkTotalFrame = frames;
    }
    mBlinkFrame = mBlinkTotalFrame;
}

void CharaFaceData::LoadRequest(const char* name) {
    mMotionParts.Destroy();
    mFile.LoadRequest(name);
}

int CharaFaceData::IsLoading() {
    if (mMotionParts.size() == 0) {
        if (mFile.IsLoading()) {
            return 1;
        }
        atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
        int motionNum = 0;
        int variationNum = 0;
        do {
            const char* cell = csv.GetNextCell();
            if (cell[0] != '\0' && cell[0] != ';') {
                if (strcmp(cell, "MOTION") == 0) {
                    motionNum++;
                } else if (strcmp(cell, "NODE_EDIT") == 0) {
                    variationNum++;
                }
            }
        } while (csv.NextLine());
        if (motionNum > 0) {
            mMotionParts.Create(motionNum, MEMORY_TAG_1);
        }
        if (variationNum > 0) {
            mNodeVariations.resize(variationNum);
        }

        int motionNo = 0;
        int variationNo = 0;
        csv.Reset();
        do {
            const char* cell = csv.GetNextCell();
            if (cell[0] != '\0' && cell[0] != ';') {
                if (strcmp(cell, "MOTION") == 0) {
                    CharaFaceControl::MotionPart& part = mMotionParts[motionNo++];
                    part.mMotionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
                    if (part.mMotionId >= 0) {
                        part.mWeight = atn::atof(csv.GetNextCell());
                        std::vector<unsigned int> nodes;
                        while (true) {
                            if (csv.GetNextCell()[0] == '\0') {
                                break;
                            }
                            nodes.push_back(atn::crc32(cell));
                        }
                        if (!nodes.empty()) {
                            part.mNodeCrcs.Create(nodes.size(), MEMORY_TAG_1);
                            for (unsigned int i = 0; i < nodes.size(); i++) {
                                part.mNodeCrcs[i] = nodes[i];
                            }
                        }
                    }
                } else if (strcmp(cell, "NODE_EDIT") == 0) {
                    mNodeVariations[variationNo++].Parse(csv);
                }
            }
        } while (csv.NextLine());
        mFile.Release();
    }
    return 0;
}
