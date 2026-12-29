#pragma once
#ifndef ATN_NODECHUNK_H
#define ATN_NODECHUNK_H

#include "atn/ChunkHeader.h"
#include "atn/Vector3.h"

namespace atn {

struct UserDataChunk;

// Mesh that belongs to a node, sizeof 0xC. The name is in LastWorld_tools.rso, assigned by elimination, those of
// the members are descriptive.
struct NodeDisplayList {
    tns::BE<int> mMaterialNo;  // +0x00
    tns::BE<int> mMeshNo;      // +0x04: index of ModelChunk::mMeshes
    tns::BE<int> mUnk08;       // +0x08, never used
};

// One node of a model file; ModelBase::NodeCallback gets it as well. Only the members used so far are listed.
// Member names without a source in their comment are descriptive.
class NodeChunk {
public:
    // Copies like those of ModelChunk, inlined in ModelBase::AddVisibleNodes and atn::CompleteMotionBuffer;
    // the names are descriptive.
    Vector3 GetMin() const { return mMin; }
    Vector3 GetMax() const { return mMax; }
    Vector3 GetTranslation() const { return mTranslation; }
    Vector3 GetRotation() const { return mRotation; }
    Vector3 GetScale() const { return mScale; }
    bool HasBox() const {  // the name is descriptive
        bool result = mHasBox != 0;
        if (mMeshNum == 0) {
            result = false;
        }
        return result;
    }

    ChunkHeader mHeader;         // +0x00
    tns::OffsetPtr<const char> mName;           // +0x10, compared with "head" at 0x802CFEAC (BattleTask::BetoModel::ScaleNode)
    tns::BE<unsigned int> mNameCrc;       // +0x14 CRC of the name (0x800928B0, 0x805660A4)
    tns::BE<int> mNodeNo;                 // +0x18: number in LOD 0, index into the node matrices
    tns::BE<int> mParentNo;               // +0x1C: -1 if none (ModelBase::DrawRegister)
    tns::BE<int> mChildNo;                // +0x20: first child, -1 if none (ModelBase::SetNodeTreeVisibleCrc)
    tns::BE<int> mNextNo;                 // +0x24: next node with the same parent, -1 if none
    unsigned char mUnk28[4];     // +0x28, never used
    tns::BE<int> mHasBox;                 // +0x2C: 0 if there is nothing to draw (ModelBase::AddVisibleNodes)
    tns::BE<int> mScaleCompensate;        // +0x30: 0 if the parent scales the whole node, not just its place (0x8009A5CC)
    BEVector3 mScale;              // +0x34 (atn::CompleteMotionBuffer)
    BEVector3 mRotation;           // +0x40, around x, y and z (CharaTask::CalcMatrixStackCallback)
    BEVector3 mTranslation;        // +0x4C
    BEVector3 mMin;                // +0x58: bounding box (ModelBase::AddVisibleNodes)
    BEVector3 mMax;                // +0x64
    tns::BE<int> mMeshNum;                // +0x70: number of meshes, 0 if there is nothing to draw (ModelBase::AddVisibleNodes)
    tns::OffsetPtr<NodeDisplayList> mDisplayLists;  // +0x74 (ModelDraw::DrawNodes)
    tns::OffsetPtr<UserDataChunk> mUserData;    // +0x78 (0x80471A68); the type is not proven
};

static_assert(sizeof(NodeDisplayList) == 0xC, "layout of the file");
static_assert(sizeof(NodeChunk) == 0x7C, "layout of the file");

}  // namespace atn

#endif  // ATN_NODECHUNK_H
