#pragma once
#ifndef ATN_MODELCHUNK_H
#define ATN_MODELCHUNK_H

#include <revolution/GX.h>

#include "atn/ChunkHeader.h"
#include "atn/NodeChunk.h"
#include "atn/Vector3.h"

namespace atn {

class MaterialChunk;
class StreamChunk;
struct StreamDescriptorChunk;

// One matrix of a skinned mesh made from the matrices of up to Num nodes (0x800910D4). The name is in
// LastWorld_tools.rso, with the arguments 2, 3 and 4, and next to it MatrixWeight1; assigned by elimination.
template <int Num>
struct MatrixWeightT {
    struct Weight {
        int mNodeNo;    // +0x00
        float mWeight;  // +0x04
    };

    int mUnk00;            // +0x00, never used
    Weight mWeights[Num];  // +0x04
};

// Matrix of a mesh that moves with one node.
struct MatrixWeight1 {
    int mUnk00;   // +0x00, never used
    int mNodeNo;  // +0x04
};

// Matrices that a model draws with, one table for each number of nodes (0x80091684). The name is in
// LastWorld_tools.rso, assigned by the four letters of the section ('mtrx').
struct MatrixChunk {
    ChunkHeader mHeader;         // +0x00
    int mMatrixCount;            // +0x10
    int mWeight1Count;           // +0x14
    MatrixWeight1* mWeight1s;    // +0x18
    int mWeight2Count;           // +0x1C
    MatrixWeightT<2>* mWeight2s;  // +0x20
    int mWeight3Count;           // +0x24
    MatrixWeightT<3>* mWeight3s;  // +0x28
    int mWeight4Count;           // +0x2C
    MatrixWeightT<4>* mWeight4s;  // +0x30
};

// Vertex array for GX, sizeof 0xC. The last one of a list is 0xFF. The name is in LastWorld_tools.rso, assigned by
// elimination.
struct StreamArrayDesc {
    GXAttr mAttr;          // +0x00
    const unsigned char* mData;  // +0x04
    unsigned int mStride;  // +0x08
};

// Commands for the GPU. The class name is in LastWorld_tools.rso (section 'dlst').
struct DisplayListChunk {
    ChunkHeader mHeader;         // +0x00
    unsigned int mSize;          // +0x10
    unsigned char* mData;        // +0x14
};

// Part of a mesh that needs ten matrices or less. The names are descriptive.
struct SubMeshChunk {
    ChunkHeader mHeader;             // +0x00
    int mMatrixNo[10];               // +0x10: -1 after the last one (atn::LoadMeshMatrices)
    DisplayListChunk* mDisplayList;  // +0x38
};

// One mesh of a model file. The names are descriptive; only the members used so far are listed.
struct MeshChunk {
    ChunkHeader mHeader;             // +0x00: from version 2 on it has its own vertex arrays (ModelDraw::DrawMesh)
    const char* mName;               // +0x10
    int mMatrixNo;                   // +0x14: -1 if the parts have their own matrices (atn::LoadMeshMatrices)
    StreamDescriptorChunk* mDescriptor;  // +0x18
    int mPositionNo;                 // +0x1C: -1 for none (LoadModel::SetupMeshes)
    int mNormalNo;                   // +0x20: -1 selects the simple kind of shadow (atn::DrawMeshCommand)
    int mColorNos[2];                // +0x24: -1 for none (LoadModel::Setup, SetupMeshes)
    int mTexCoordNos[8];             // +0x2C: -1 for none (LoadModel::SetupMeshes)
    int mSubMeshNum;                 // +0x4C
    SubMeshChunk** mSubMeshes;       // +0x50
    StreamArrayDesc* mArrays;        // +0x54
};

// Node with the CRC of its name. The name is in LastWorld_tools.rso, assigned by elimination.
struct NodeCRCTableEntry {
    int mNodeNo;        // +0x00
    unsigned int mCrc;  // +0x04
};

// Content of a model file, returned by LH_Model. Only the members used so far are listed.
class ModelChunk {
public:
    // Both weak, the names are descriptive.
    Vector3 GetMax() const { return mMax; }  // 0x8008CCC0
    Vector3 GetMin() const { return mMin; }  // 0x8008CCD4
    Vector3 GetCenter() const { return (GetMax() + GetMin()) * 0.5f; }
    float GetRadius() const { return 0.5f * (GetMax() - GetMin()).GetLength(); }

    // The name is in LastWorld_tools.rso, whose debug symbols have it behind the members of ModelChunk; the size of the
    // record fits one member with four letters.
    struct Name {
        const char* name;  // +0x00
    };

    ChunkHeader mHeader;     // +0x00
    Vector3 mMin;                   // +0x10: bounding box
    Vector3 mMax;                   // +0x1C
    int mVertexCount;               // +0x28 (0x80470D40)
    StreamChunk** mStreams;         // +0x2C (LayerOcclusionCPU::DrawChunk)
    int mMaterialCount;             // +0x30
    MaterialChunk** mMaterials;     // +0x34: may be null
    MatrixChunk* mMatrixChunk;      // +0x38
    int mMeshNum;                   // +0x3C
    MeshChunk** mMeshes;            // +0x40 (ModelDraw::DrawMesh)
    int mNodeCount;                 // +0x44 (0x80091CEC)
    NodeChunk** mNodes;             // +0x48: one per node (QuadrupedTask::MotionCallback)
    NodeCRCTableEntry* mNodeCRCTable;  // +0x4C: one per node, in the order of the CRCs (0x800A09D0)
    Name mMaterialNames[1];         // +0x50: mMaterialCount entries
};

}  // namespace atn

#endif  // ATN_MODELCHUNK_H
