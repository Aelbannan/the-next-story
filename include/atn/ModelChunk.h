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
        tns::BE<int> mNodeNo;    // +0x00
        tns::BE<float> mWeight;  // +0x04
    };

    tns::BE<int> mUnk00;            // +0x00, never used
    Weight mWeights[Num];  // +0x04
};

// Matrix of a mesh that moves with one node.
struct MatrixWeight1 {
    tns::BE<int> mUnk00;   // +0x00, never used
    tns::BE<int> mNodeNo;  // +0x04
};

// Matrices that a model draws with, one table for each number of nodes (0x80091684). The name is in
// LastWorld_tools.rso, assigned by the four letters of the section ('mtrx').
struct MatrixChunk {
    ChunkHeader mHeader;         // +0x00
    tns::BE<int> mMatrixCount;            // +0x10
    tns::BE<int> mWeight1Count;           // +0x14
    tns::OffsetPtr<MatrixWeight1> mWeight1s;    // +0x18
    tns::BE<int> mWeight2Count;           // +0x1C
    tns::OffsetPtr<MatrixWeightT<2>> mWeight2s;  // +0x20
    tns::BE<int> mWeight3Count;           // +0x24
    tns::OffsetPtr<MatrixWeightT<3>> mWeight3s;  // +0x28
    tns::BE<int> mWeight4Count;           // +0x2C
    tns::OffsetPtr<MatrixWeightT<4>> mWeight4s;  // +0x30
};

// Vertex array for GX. The last one of a list is 0xFF. The name is in LastWorld_tools.rso, assigned by elimination.
// Meshes of version 2 have a list of them in the file (StreamArrayRecord); LoadModel makes this one for all meshes.
struct StreamArrayDesc {
    GXAttr mAttr;          // +0x00
    const unsigned char* mData;  // +0x04
    unsigned int mStride;  // +0x08
    unsigned int mSize;    // in bytes, not on the Wii (atn::SetVertexArray)
};

// StreamArrayDesc as it is in a file, sizeof 0xC. The name is descriptive.
struct StreamArrayRecord {
    tns::BE<GXAttr> mAttr;          // +0x00
    tns::BE<unsigned int> mUnk04;   // +0x04: LoadModel put the address of the data here on the Wii
    tns::BE<unsigned int> mStride;  // +0x08
};

// Commands for the GPU. The class name is in LastWorld_tools.rso (section 'dlst').
struct DisplayListChunk {
    ChunkHeader mHeader;         // +0x00
    tns::BE<unsigned int> mSize;          // +0x10
    tns::OffsetPtr<unsigned char> mData;        // +0x14
};

// Part of a mesh that needs ten matrices or less. The names are descriptive.
struct SubMeshChunk {
    ChunkHeader mHeader;             // +0x00
    tns::BE<int> mMatrixNo[10];               // +0x10: -1 after the last one (atn::LoadMeshMatrices)
    tns::OffsetPtr<DisplayListChunk> mDisplayList;  // +0x38
};

// One mesh of a model file. The names are descriptive; only the members used so far are listed.
struct MeshChunk {
    ChunkHeader mHeader;             // +0x00: from version 2 on it has its own vertex arrays (ModelDraw::DrawMesh)
    tns::OffsetPtr<const char> mName;               // +0x10
    tns::BE<int> mMatrixNo;                   // +0x14: -1 if the parts have their own matrices (atn::LoadMeshMatrices)
    tns::OffsetPtr<StreamDescriptorChunk> mDescriptor;  // +0x18
    tns::BE<int> mPositionNo;                 // +0x1C: -1 for none (LoadModel::SetupMeshes)
    tns::BE<int> mNormalNo;                   // +0x20: -1 selects the simple kind of shadow (atn::DrawMeshCommand)
    tns::BE<int> mColorNos[2];                // +0x24: -1 for none (LoadModel::Setup, SetupMeshes)
    tns::BE<int> mTexCoordNos[8];             // +0x2C: -1 for none (LoadModel::SetupMeshes)
    tns::BE<int> mSubMeshNum;                 // +0x4C
    tns::OffsetPtr<tns::OffsetPtr<SubMeshChunk>> mSubMeshes;       // +0x50
    tns::OffsetPtr<StreamArrayRecord> mArrays;        // +0x54
};

// Node with the CRC of its name. The name is in LastWorld_tools.rso, assigned by elimination.
struct NodeCRCTableEntry {
    tns::BE<int> mNodeNo;        // +0x00
    tns::BE<unsigned int> mCrc;  // +0x04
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
        tns::OffsetPtr<const char> name;  // +0x00
    };

    ChunkHeader mHeader;     // +0x00
    BEVector3 mMin;                   // +0x10: bounding box
    BEVector3 mMax;                   // +0x1C
    tns::BE<int> mVertexCount;               // +0x28 (0x80470D40)
    tns::OffsetPtr<tns::OffsetPtr<StreamChunk>> mStreams;         // +0x2C (LayerOcclusionCPU::DrawChunk)
    tns::BE<int> mMaterialCount;             // +0x30
    tns::OffsetPtr<tns::OffsetPtr<MaterialChunk>> mMaterials;     // +0x34: may be null
    tns::OffsetPtr<MatrixChunk> mMatrixChunk;      // +0x38
    tns::BE<int> mMeshNum;                   // +0x3C
    tns::OffsetPtr<tns::OffsetPtr<MeshChunk>> mMeshes;            // +0x40 (ModelDraw::DrawMesh)
    tns::BE<int> mNodeCount;                 // +0x44 (0x80091CEC)
    tns::OffsetPtr<tns::OffsetPtr<NodeChunk>> mNodes;             // +0x48: one per node (QuadrupedTask::MotionCallback)
    tns::OffsetPtr<NodeCRCTableEntry> mNodeCRCTable;  // +0x4C: one per node, in the order of the CRCs (0x800A09D0)
    Name mMaterialNames[1];         // +0x50: mMaterialCount entries
};

static_assert(sizeof(MatrixWeightT<4>) == 0x24, "layout of the file");
static_assert(sizeof(MatrixChunk) == 0x34, "layout of the file");
static_assert(sizeof(DisplayListChunk) == 0x18, "layout of the file");
static_assert(sizeof(SubMeshChunk) == 0x3C, "layout of the file");
static_assert(sizeof(MeshChunk) == 0x58, "layout of the file");
static_assert(sizeof(ModelChunk) == 0x54, "layout of the file");

}  // namespace atn

#endif  // ATN_MODELCHUNK_H
