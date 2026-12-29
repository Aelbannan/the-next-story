#pragma once
#ifndef ATN_COLLIDATA_H
#define ATN_COLLIDATA_H

#include "HcChunkFile.h"
#include "atn/AABB.h"
#include "atn/ColliBase.h"
#include "atn/ColliBox.h"
#include "atn/Vector4.h"

namespace atn {

// The files that ColliObject and ColliTree load, and the tests of a shape against them. The names are descriptive.

// Triangle as it is in the files, plain floats: the readers (0x8043F694, 0x80440280) index them in loops.
struct ColliTriangleData {
    float mVertex0[3];  // +0x00
    float mVertex1[3];  // +0x0C
    float mVertex2[3];  // +0x18
    float mNormal[3];   // +0x24
    float mCenter[3];   // +0x30
    float mRadius;      // +0x3C
};

// ColliMeshTriangle as it is in the files, sizeof 0x44.
struct ColliMeshTriangleData : ColliTriangleData {
    unsigned int mAttribute;  // +0x40, index
};

// sizeof 0x44.
struct ColliMeshTriangle : Triangle {
    ChunkPointer<ColliAttribute> mAttribute;  // +0x40
};

// The triangles of a node with the sphere around them.
struct ColliMesh {
    unsigned int mUnk00;            // +0x00, 1 in all files, never read
    unsigned int mTriangleNum;      // +0x04
    ChunkPointer<ColliMeshTriangle> mTriangles;  // +0x08, null: only the sphere is tested
    float mCenter[3];               // +0x0C
    float mRadius;                  // +0x18
};

// sizeof 0x68, at least; the box is only known from HcColliObjectReader::SwapNode.
struct ColliNode {
    enum {
        FLAG_TRANSLATE = 1,
        FLAG_ROTATE = 4,
        FLAG_SCALE = 8
    };

    unsigned int mId;        // +0x00, below HC_COLLI_OBJECT::mNodeIdNum, never read
    unsigned int mUnk04;     // +0x04, 0 in all files, never read
    unsigned int mFlags;     // +0x08
    ChunkPointer<ColliMesh> mMesh;  // +0x0C, may be null
    float mTranslation[3];   // +0x10
    float mRotation[4];      // +0x1C, angles
    float mScale[3];         // +0x2C
    ChunkPointer<ColliNode> mChild;  // +0x38
    ChunkPointer<ColliNode> mNext;   // +0x3C
    char mName[16];          // +0x40, text like "pCube1", never read
    float mBoxMin[3];        // +0x50
    float mBoxMax[3];        // +0x5C
};

struct ColliTreeItem {
    ChunkPointer<ColliAttribute> mAttribute;  // +0x00
    unsigned int mUnk04;         // +0x04, never used
    Triangle mTriangle;          // +0x08
};

// ColliTreeItem as it is in the files, sizeof 0x48.
struct ColliTreeItemData {
    unsigned int mAttribute;      // +0x00, offset, 1: none
    unsigned int mUnk04;          // +0x04, 0 in all files, never read
    ColliTriangleData mTriangle;  // +0x08
};

// Box with the triangles inside it. The first four children are in the lower half (z), the others in the upper half.
struct ColliTreeNode {
    // Inlined in ColliTree::InitGrid, the names are descriptive.
    Vector3 GetMin() const { return Vector3(&mBox.mMin.x); }
    Vector3 GetMax() const { return Vector3(&mBox.mMax.x); }

    int mItemNum;                // +0x00
    AABB mBox;                   // +0x04
    ChunkPointer<ColliTreeNode> mChildren[8];           // +0x1C
    ChunkPointer<ChunkPointer<ColliTreeItem> > mItems;  // +0x3C
};

static_assert(sizeof(ColliMeshTriangle) == 0x44 && sizeof(ColliMeshTriangleData) == 0x44);
static_assert(sizeof(ColliMesh) == 0x1C && sizeof(ColliNode) == 0x68);
static_assert(sizeof(ColliTreeItem) == 0x48 && sizeof(ColliTreeItemData) == 0x48 && sizeof(ColliTreeNode) == 0x40);

}  // namespace atn

// Contents of the files of ColliObject and ColliTree. The two names are in LastWorld_tools.rso, assigned by their use.
struct HC_COLLI_OBJECT {
    unsigned int mUnk00;      // +0x00, 0x00100000 in all files, never read
    unsigned int mUnk04;      // +0x04, 0 in all files, never read
    unsigned int mNodeIdNum;  // +0x08, highest ColliNode::mId + 1 in all files, never read
    ChunkPointer<atn::ColliNode> mNodes;  // +0x0C
};

struct HC_COLLI_OCT_TREE_IMAGE {
    // Inlined in ColliTree::InitGrid, the name is descriptive.
    atn::Vector3 GetCenter() const { return atn::Vector3(&mCenter.x); }

    unsigned int mUnk00;        // +0x00, 0x00100000 in all files, never read
    unsigned int mUnk04;        // +0x04, 0 in all files, never read
    atn::Vector3 mCenter;       // +0x08, middle of the box of mRoot in all files
    ChunkPointer<atn::ColliTreeNode> mRoot;  // +0x14
};

static_assert(sizeof(HC_COLLI_OBJECT) == 0x10 && sizeof(HC_COLLI_OCT_TREE_IMAGE) == 0x18);

namespace atn {

// Fill up to count entries and return how many there are. Triangles with a flag of the mask are left out, and all
// triangles with another attribute id if the attribute is not negative.
int HitSphereMesh(ColliResult* entry, int count, const Sphere& query, ColliMesh* mesh, const Matrix3x4& matrix,
                  const Sphere& bound, unsigned int mask, int attribute, float scale);  // 0x80059660, name descriptive
int HitSegmentMesh(ColliResult* entry, int count, const Segment& query, ColliMesh* mesh,
                   const Matrix3x4& matrix, const Sphere& bound, unsigned int mask, int attribute,
                   float scale);  // 0x80059784, name descriptive
int HitCapsuleMesh(ColliResult* entry, int count, const Capsule& query, ColliMesh* mesh,
                   const Matrix3x4& matrix, const Sphere& bound, unsigned int mask, int attribute,
                   float scale);  // 0x80059A40, name descriptive

int HitSphereObject(ColliResult* entry, int count, const Sphere& query, HC_COLLI_OBJECT* data,
                    const Matrix3x4& matrix, unsigned int mask, int attribute);  // 0x80059B5C, name descriptive
int HitSphereNodes(ColliResult* entry, int count, const Sphere& query, const ColliNode* node, const Matrix3x4& matrix,
                   const Vector3& scale, unsigned int mask, int attribute);  // 0x80059BAC, name descriptive
int HitSegmentObject(ColliResult* entry, int count, const Segment& query, HC_COLLI_OBJECT* data,
                     const Matrix3x4& matrix, unsigned int mask, int attribute);  // 0x8005A084, name descriptive
// 0x8005A0D4, name descriptive
int HitSegmentNodes(ColliResult* entry, int count, const Segment& query, const ColliNode* node,
                    const Matrix3x4& matrix, const Vector3& scale, unsigned int mask, int attribute);
int HitCapsuleObject(ColliResult* entry, int count, const Capsule& query, HC_COLLI_OBJECT* data,
                     const Matrix3x4& matrix, unsigned int mask, int attribute);  // 0x8005A5AC, name descriptive
// 0x8005A5FC, name descriptive
int HitCapsuleNodes(ColliResult* entry, int count, const Capsule& query, const ColliNode* node,
                    const Matrix3x4& matrix, const Vector3& scale, unsigned int mask, int attribute);

// 0x8005AAD4, name descriptive
int HitSphereTree(ColliResult* entry, int count, const Sphere& query, const HC_COLLI_OCT_TREE_IMAGE* data,
                  unsigned int mask, int attribute);
int HitSphereTreeNode(ColliResult* entry, int count, const Sphere& query, const ColliTreeNode* node, unsigned int mask,
                      int attribute);  // 0x8005AADC, name descriptive
int HitSegmentTree(ColliResult* entry, int count, const Segment& query, const HC_COLLI_OCT_TREE_IMAGE* data,
                   unsigned int mask, int attribute);  // 0x8005AD74, name descriptive
int HitSegmentTreeNode(ColliResult* entry, int count, const Segment& query, const ColliTreeNode* node,
                       unsigned int mask, int attribute);  // 0x8005AD7C, name descriptive
int HitCapsuleTree(ColliResult* entry, int count, const Capsule& query, const HC_COLLI_OCT_TREE_IMAGE* data,
                   unsigned int mask, int attribute);  // 0x8005B05C, name descriptive
int HitCapsuleTreeNode(ColliResult* entry, int count, const Capsule& query, const ColliTreeNode* node,
                       unsigned int mask, int attribute);  // 0x8005B064, name descriptive

}  // namespace atn

#endif  // ATN_COLLIDATA_H
