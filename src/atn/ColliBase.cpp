#include "atn/ColliBase.h"

#include "atn/ColliSphere.h"
#include "atn/ColliCapsule.h"
#include "atn/ColliBox.h"
#include "atn/ColliObject.h"
#include "atn/ColliTree.h"
#include "atn/ColliData.h"
#include "atn/ColliUtil.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"

#include <revolution/GX.h>

// Starts at the constructor of ColliBase (0x80056DB8). The classes share one source file: their dtors are
// emitted together at the end (0x800593F4-0x80059660) and their vtables sit in reverse class
// order at 0x80777588-0x807776C8.
namespace atn {

ColliBase::ColliBase(int type)
    : mType(type), mFlags(0), mOwner(0) {
    if (ColliList::instance_ != 0) {
        ColliList::instance_->Add(this);
    }
}

ColliBase::~ColliBase() {
    if (ColliList::instance_ != 0) {
        ColliList::instance_->Remove(this);
    }
}

bool ColliBase::IsNearGridPos(const ColliAreaCheckInfo& position) const {
    if (mAreaInfo.mX == -1 || position.mX == -1) {
        return true;
    }
    int size = position.mSize + MAX(0, mAreaInfo.mSize - 1);
    if (position.mX - size <= mAreaInfo.mX && mAreaInfo.mX <= position.mX + size &&
        position.mY - size <= mAreaInfo.mY && mAreaInfo.mY <= position.mY + size) {
        return true;
    }
    return false;
}

int ColliSphere::CollideSphere(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                          unsigned int attribute) {
    if (count > 0 && HitSphereSphere(entry, *query, mShape)) {
        entry->mAttribute = &mData;
        entry->mOwner = this;
        return 1;
    }
    return 0;
}

int ColliSphere::CollideSegment(ColliResult* entry, int count, Segment* query, unsigned int mask,
                          unsigned int attribute) {
    if (count > 0 && HitSegmentSphere(entry, *query, mShape)) {
        entry->mAttribute = &mData;
        entry->mOwner = this;
        return 1;
    }
    return 0;
}

int ColliSphere::CollideCapsule(ColliResult* entry, int count, Capsule* query, unsigned int mask,
                          unsigned int attribute) {
    if (count > 0 && HitCapsuleSphere(entry, *query, mShape)) {
        entry->mAttribute = &mData;
        entry->mOwner = this;
        return 1;
    }
    return 0;
}

void ColliSphere::Draw(int unused1, int color, int attrColor, int unused2) {
    DrawHelper::instance_->DrawLineSphere(mShape.mCenter, mShape.mRadius, 0.0f, 0xFF00FF00);
}

void ColliSphere::UpdateGridPos(const ColliVec* vec) {
    Vector3 grid = mShape.mCenter - vec->mOrigin;
    grid /= vec->mCellSize;
    mAreaInfo.mX = (int)grid.x;
    mAreaInfo.mY = (int)grid.z;
    mAreaInfo.mSize = (int)(mShape.mRadius / vec->mCellSize) + 1;
}

int ColliCapsule::CollideSphere(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                           unsigned int attribute) {
    if (count > 0) {
        if ((mFlags & FLAG_CHARA) == FLAG_CHARA && 3.0f * mShape.mRadius < query->mRadius) {
            return 0;
        }
        Capsule shape = mShape;
        if ((mFlags & FLAG_UPRIGHT) == FLAG_UPRIGHT) {
            Vector3 diff = shape.mEnd - shape.mStart;
            float length = diff.GetLength();
            shape.mEnd = shape.mStart;
            if (length < 0.0001f) {
                length = 0.0001f;
            }
            shape.mEnd.y += length;
        }
        if (HitSphereCapsule(entry, *query, shape)) {
            entry->mAttribute = &mData;
            entry->mOwner = this;
            return 1;
        }
    }
    return 0;
}

int ColliCapsule::CollideSegment(ColliResult* entry, int count, Segment* query, unsigned int mask,
                                 unsigned int attribute) {
    if (count > 0) {
        if ((mask & ColliList::QUERY_UPRIGHT) == ColliList::QUERY_UPRIGHT && (mFlags & FLAG_UPRIGHT) == FLAG_UPRIGHT) {
            Capsule shape = mShape;
            float length = (shape.mEnd - shape.mStart).GetLength();
            shape.mEnd = shape.mStart;
            if (length < 0.0001f) {
                length = 0.0001f;
            }
            shape.mEnd.y += length;
            if (HitSegmentCapsule(entry, *query, shape)) {
                entry->mAttribute = &mData;
                entry->mOwner = this;
                return 1;
            }
        } else if (HitSegmentCapsule(entry, *query, mShape)) {
            entry->mAttribute = &mData;
            entry->mOwner = this;
            return 1;
        }
    }
    return 0;
}

int ColliCapsule::CollideCapsule(ColliResult* entry, int count, Capsule* query, unsigned int mask,
                           unsigned int attribute) {
    if (count > 0 && HitCapsuleCapsule(entry, *query, mShape)) {
        entry->mAttribute = &mData;
        entry->mOwner = this;
        return 1;
    }
    return 0;
}

void ColliCapsule::Draw(int unused1, int color, int attrColor, int unused2) {
    atn::DrawHelper::instance_->DrawCapsule(mShape.mStart, mShape.mEnd, mShape.mRadius, 0.0f, 0xFF00FF00);
}

void ColliCapsule::UpdateGridPos(const ColliVec* vec) {
    Vector3 start = mShape.mStart - vec->mOrigin;
    Vector3 end = mShape.mEnd - vec->mOrigin;
    Vector3 grid = (start + end) * 0.5f;
    grid /= vec->mCellSize;
    mAreaInfo.mX = (int)grid.x;
    mAreaInfo.mY = (int)grid.z;
    mAreaInfo.mSize = (int)((mShape.mRadius + (end - start).GetLength()) / vec->mCellSize) + 1;
}

void ColliBox::SetBox(const Vector3& position, const Vector3& rotation, const Vector3& halfSize) {
    Matrix3x4 matrix = TransMatrix(position);
    matrix.Rotate(rotation);
    mShape.mMatrix = matrix;
    mShape.mHalfSize = halfSize;
    CreateTriangles();
}

void ColliBox::CreateTriangles() {
    Vector3 vertices[8];
    vertices[0].Set(-mShape.mHalfSize.x, -mShape.mHalfSize.y, -mShape.mHalfSize.z);
    vertices[1].Set(-mShape.mHalfSize.x, mShape.mHalfSize.y, -mShape.mHalfSize.z);
    vertices[2].Set(mShape.mHalfSize.x, -mShape.mHalfSize.y, -mShape.mHalfSize.z);
    vertices[3].Set(mShape.mHalfSize.x, mShape.mHalfSize.y, -mShape.mHalfSize.z);
    vertices[4].Set(-mShape.mHalfSize.x, -mShape.mHalfSize.y, mShape.mHalfSize.z);
    vertices[5].Set(-mShape.mHalfSize.x, mShape.mHalfSize.y, mShape.mHalfSize.z);
    vertices[6].Set(mShape.mHalfSize.x, -mShape.mHalfSize.y, mShape.mHalfSize.z);
    vertices[7].Set(mShape.mHalfSize.x, mShape.mHalfSize.y, mShape.mHalfSize.z);
    for (int i = 0; i < 8; i++) {
        vertices[i].Transform(mShape.mMatrix);
    }
    SetTriangle(&mParts[0], vertices[0], vertices[1], vertices[2]);
    SetTriangle(&mParts[1], vertices[3], vertices[2], vertices[1]);
    SetTriangle(&mParts[2], vertices[2], vertices[3], vertices[6]);
    SetTriangle(&mParts[3], vertices[7], vertices[6], vertices[3]);
    SetTriangle(&mParts[4], vertices[1], vertices[0], vertices[5]);
    SetTriangle(&mParts[5], vertices[4], vertices[5], vertices[0]);
    SetTriangle(&mParts[6], vertices[5], vertices[4], vertices[7]);
    SetTriangle(&mParts[7], vertices[6], vertices[7], vertices[4]);
    SetTriangle(&mParts[8], vertices[4], vertices[0], vertices[6]);
    SetTriangle(&mParts[9], vertices[2], vertices[6], vertices[0]);
    SetTriangle(&mParts[10], vertices[7], vertices[3], vertices[5]);
    SetTriangle(&mParts[11], vertices[1], vertices[5], vertices[3]);
}

void ColliBox::SetTriangle(Triangle* triangle, const Vector3& vertex0, const Vector3& vertex1,
                           const Vector3& vertex2) {
    triangle->mVertex0 = vertex0;
    triangle->mVertex1 = vertex1;
    triangle->mVertex2 = vertex2;
    Vector3 edge1 = vertex1 - vertex0;
    Vector3 edge2 = vertex2 - vertex0;
    Vector3 cross = edge1.Cross(edge2);
    triangle->mNormal = cross;
    triangle->mNormal.Normalize();
    triangle->mCenter.Set(0.5f * (vertex1.x + vertex2.x), 0.5f * (vertex1.y + vertex2.y),
                          0.5f * (vertex1.z + vertex2.z));
    triangle->mRadius = (vertex0 - triangle->mCenter).GetLength();
}

int ColliBox::CollideSphere(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                       unsigned int attribute) {
    if (count > 0 && IsOverlap(*query, mShape)) {
        int hits = 0;
        for (int i = 0; i < 12; i++) {
            if (HitSphereTriangle(entry, *query, mParts[i])) {
                entry->mAttribute = &mData;
                entry->mOwner = this;
                entry++;
                hits++;
                if (hits >= count) {
                    break;
                }
            }
        }
        return hits;
    }
    return 0;
}

int ColliBox::CollideSegment(ColliResult* entry, int count, Segment* query, unsigned int mask,
                       unsigned int attribute) {
    if (count > 0 && IsOverlap(*query, mShape)) {
        int hits = 0;
        for (int i = 0; i < 12; i++) {
            if (HitSegmentTriangle(entry, *query, mParts[i])) {
                entry->mAttribute = &mData;
                entry->mOwner = this;
                entry++;
                hits++;
                if (hits >= count) {
                    break;
                }
            }
        }
        return hits;
    }
    return 0;
}

int ColliBox::CollideCapsule(ColliResult* entry, int count, Capsule* query, unsigned int mask,
                       unsigned int attribute) {
    if (count > 0 && IsOverlap(*query, mShape)) {
        int hits = 0;
        for (int i = 0; i < 12; i++) {
            if (HitCapsuleTriangle(entry, *query, mParts[i])) {
                entry->mAttribute = &mData;
                entry->mOwner = this;
                entry++;
                hits++;
                if (hits >= count) {
                    break;
                }
            }
        }
        return hits;
    }
    return 0;
}

void ColliBox::Draw(int unused1, int color, int attrColor, int unused2) {
    DrawHelper::instance_->DrawBox(Vector3(0.0f, 0.0f, 0.0f), mShape.mHalfSize, 0.0f, 0xFF00FF00, &mShape.mMatrix);
}

void ColliBox::UpdateGridPos(const ColliVec* vec) {
    Sphere bound;
    bound.mCenter = mShape.mMatrix.GetTranslation();
    bound.mRadius = mShape.mHalfSize.GetLength();
    Vector3 grid = bound.mCenter - vec->mOrigin;
    grid /= vec->mCellSize;
    mAreaInfo.mX = (int)grid.x;
    mAreaInfo.mY = (int)grid.z;
    mAreaInfo.mSize = (int)(bound.mRadius / vec->mCellSize) + 1;
}

ColliObject::ColliObject() : ColliBase(3), mColliData(0) {
    mMatrix.SetIdentity();
}

void ColliObject::LoadRequest(const char* name) {
    mHandle.LoadRequest(name);
    mColliData = 0;
}

int ColliObject::IsLoading() {
    if (mColliData != 0) {
        return 0;
    }
    if (mHandle.IsLoading() != 0) {
        return 1;
    }
    mColliData = mHandle.GetObjectData();
    return 0;
}

int ColliObject::CollideSphere(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                          unsigned int attribute) {
    if (!IsOverlap(*query, mBound)) {
        return 0;
    }
    int hits = HitSphereObject(entry, count, *query, mColliData, mMatrix, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

int ColliObject::CollideSegment(ColliResult* entry, int count, Segment* query, unsigned int mask,
                          unsigned int attribute) {
    if (!IsOverlap(*query, mBound)) {
        return 0;
    }
    int hits = HitSegmentObject(entry, count, *query, mColliData, mMatrix, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

int ColliObject::CollideCapsule(ColliResult* entry, int count, Capsule* query, unsigned int mask,
                          unsigned int attribute) {
    if (!IsOverlap(*query, mBound)) {
        return 0;
    }
    int hits = HitCapsuleObject(entry, count, *query, mColliData, mMatrix, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

void ColliObject::Draw(int unused1, int color, int attrColor, int unused2) {
    if (mColliData != 0) {
        DrawHelper::instance_->DrawColliObject(this, unused1, color, attrColor, unused2, 0.0f);
    }
}

int ColliObject::DrawEdges(int color, int attrColor, int unused) {
    return DrawNodeEdges(0, 0, 0, mColliData->mNodes, color, attrColor, unused);
}

int ColliObject::DrawNodeEdges(int unused1, int unused2, int count, ColliNode* node, int unusedColor, int attrColor,
                               int unused3) {
    if (node->mMesh != 0 && node->mMesh->mTriangles != 0) {
        for (unsigned int i = 0; i < node->mMesh->mTriangleNum; i++) {
            const Triangle& triangle = node->mMesh->mTriangles[i];
            Vector3 vertex0;
            Vector3 vertex1;
            Vector3 vertex2;
            vertex0.x = triangle.mVertex0.x;
            vertex0.y = triangle.mVertex0.y;
            vertex0.z = triangle.mVertex0.z;
            vertex1.x = triangle.mVertex1.x;
            vertex1.y = triangle.mVertex1.y;
            vertex1.z = triangle.mVertex1.z;
            vertex2.x = triangle.mVertex2.x;
            vertex2.y = triangle.mVertex2.y;
            vertex2.z = triangle.mVertex2.z;
            Matrix3x4 matrix(mMatrix);
            Vector3 translation = matrix.GetTranslation();
            matrix.ClearTranslation();
            vertex0 = translation + vertex0 * matrix;
            vertex1 = translation + vertex1 * matrix;
            vertex2 = translation + vertex2 * matrix;
            GXBegin(GX_LINESTRIP, GX_VTXFMT0, 4);
            GXPosition3f32(vertex0.x, vertex0.y, vertex0.z);
            GXPosition3f32(vertex1.x, vertex1.y, vertex1.z);
            GXPosition3f32(vertex2.x, vertex2.y, vertex2.z);
            GXPosition3f32(vertex0.x, vertex0.y, vertex0.z);
            GXEnd();
            count += 3;
        }
    }
    if (node->mNext != 0) {
        count = DrawNodeEdges(unused1, unused2, count, node->mNext, unusedColor, attrColor, unused3);
    }
    if (node->mChild != 0) {
        count = DrawNodeEdges(unused1, unused2, count, node->mChild, unusedColor, attrColor, unused3);
    }
    return count;
}

void ColliObject::UpdateGridPos(const ColliVec* vec) {
    Vector3 grid = mBound.mCenter - vec->mOrigin;
    grid /= vec->mCellSize;
    mAreaInfo.mX = (int)grid.x;
    mAreaInfo.mY = (int)grid.z;
    mAreaInfo.mSize = (int)(mBound.mRadius / vec->mCellSize) + 1;
}

void ColliObject::UpdateBound() {
    const Sphere* bound = mHandle.GetBound();
    if (bound != 0) {
        mBound.mCenter = bound->mCenter;
        mBound.mRadius = bound->mRadius;
        mBound.mCenter.Transform(mMatrix);
        mBound.mRadius *= GetScale(mMatrix).GetLength();
    } else {
        mBound.mCenter.x = 0.0f;
        mBound.mCenter.y = 0.0f;
        mBound.mCenter.z = 0.0f;
        mBound.mRadius = 0.0f;
    }
}

ColliTree::ColliTree() : ColliBase(4), mColliData(0) {
    mFlags |= FLAG_TREE;
    mMatrix.SetIdentity();
}

void ColliTree::LoadRequest(const char* name) {
    mHandle.LoadRequest(name);
    mColliData = 0;
}

int ColliTree::IsLoading() {
    if (mColliData != 0) {
        return 0;
    }
    if (mHandle.IsLoading() != 0) {
        return 1;
    }
    mColliData = mHandle.GetTreeData();
    return 0;
}

int ColliTree::CollideSphere(ColliResult* entry, int count, Sphere* query, unsigned int mask,
                        unsigned int attribute) {
    int hits = HitSphereTree(entry, count, *query, mColliData, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

int ColliTree::CollideSegment(ColliResult* entry, int count, Segment* query, unsigned int mask,
                        unsigned int attribute) {
    int hits = HitSegmentTree(entry, count, *query, mColliData, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

int ColliTree::CollideCapsule(ColliResult* entry, int count, Capsule* query, unsigned int mask,
                        unsigned int attribute) {
    int hits = HitCapsuleTree(entry, count, *query, mColliData, mask, attribute);
    for (int i = 0; i < hits; i++) {
        entry[i].mOwner = this;
    }
    return hits;
}

void ColliTree::InitGrid(ColliVec* grid) {
    if (grid->mTree == 0) {
        grid->mTree = this;
        grid->mOrigin = GetData()->mRoot->GetMin() + GetData()->GetCenter();
        grid->mMax = GetData()->mRoot->GetMax() + GetData()->GetCenter();
        grid->mCellSize = 20.0f;
        grid->mCellNumX = (int)((grid->mMax.x - grid->mOrigin.x) / grid->mCellSize) + 1;
    } else {
        Vector3 gridMin = grid->mOrigin;
        Vector3 gridMax = grid->mMax;
        Vector3 min = GetData()->mRoot->GetMin() + GetData()->GetCenter();
        Vector3 max = GetData()->mRoot->GetMax() + GetData()->GetCenter();
        MinVector(&grid->mOrigin, &gridMin, &min);
        MaxVector(&grid->mMax, &gridMax, &max);
        grid->mCellSize = 20.0f;
        grid->mCellNumX = (int)((grid->mMax.x - grid->mOrigin.x) / grid->mCellSize) + 1;
    }
}

void ColliTree::Draw(int unused1, int color, int attrColor, int unused2) {
    if (mColliData != 0 && mColliData->mRoot != 0) {
        DrawHelper::instance_->DrawColliTree(this, unused1, color, attrColor, unused2, 1500.0f);
    }
}

int ColliTree::DrawEdges(int color, int attrColor, int unused) {
    return DrawNodeEdges(0, 0x30, 0, mColliData->mRoot, color, attrColor, unused);
}

int ColliTree::DrawNodeEdges(int unused1, int unused2, int count, ColliTreeNode* node, int unusedColor, int attrColor,
                             int unused3) {
    if (RenderManager::instance_->GetCamera().GetFrustum().IsVisible(node->mBox) == 0) {
        return count;
    }
    ChunkPointer<ColliTreeItem>* items = node->mItems;
    if (items != 0) {
        unsigned int color = 0xFFFFFFFF;
        for (int i = 0; i < node->mItemNum; items++, i++) {
            const ColliTreeItem* item = *items;
            if (attrColor != 0) {
                if (item->mAttribute != 0) {
                    color = item->mAttribute->mColor;
                } else {
                    color = 0xFFFFFFFF;
                }
            }
            const Triangle& triangle = item->mTriangle;
            GXBegin(GX_LINESTRIP, GX_VTXFMT0, 4);
            GXPosition3f32(triangle.mVertex0.x, triangle.mVertex0.y, triangle.mVertex0.z);
            GXColor1u32(color << 8 | color >> 24);
            GXPosition3f32(triangle.mVertex1.x, triangle.mVertex1.y, triangle.mVertex1.z);
            GXColor1u32(color << 8 | color >> 24);
            GXPosition3f32(triangle.mVertex2.x, triangle.mVertex2.y, triangle.mVertex2.z);
            GXColor1u32(color << 8 | color >> 24);
            GXPosition3f32(triangle.mVertex0.x, triangle.mVertex0.y, triangle.mVertex0.z);
            GXColor1u32(color << 8 | color >> 24);
            GXEnd();
            count += 3;
        }
    }
    for (int i = 0; i < 8; i++) {
        if (node->mChildren[i] != 0) {
            count = DrawNodeEdges(unused1, unused2, count, node->mChildren[i], unusedColor, attrColor, unused3);
        }
    }
    return count;
}

}  // namespace atn
