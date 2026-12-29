#pragma once
#ifndef ATN_COLLIOBJECT_H
#define ATN_COLLIOBJECT_H
#include "atn/ColliBase.h"
#include "atn/LH_ColliObject.h"
#include "atn/Matrix3x4.h"

struct HC_COLLI_OBJECT;

namespace atn {
struct ColliNode;

class ColliObject : public ColliBase {
public:
    ColliObject();
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    virtual void Draw(int unused1, int color, int attrColor, int unused2);
    virtual void UpdateGridPos(const ColliVec* vec);

    void LoadRequest(const char* name);
    int IsLoading();
    // 0x800584B4, name descriptive: draws the edges, returns the vertex count
    int DrawEdges(int color, int attrColor, int unused);
    void UpdateBound();  // 0x800588FC, name descriptive: updates the bounding sphere from the matrix

    void SetMatrix(const Matrix3x4& mtx) {
        mMatrix = mtx;
        UpdateBound();
    }

private:
    // 0x800584D8, name descriptive
    int DrawNodeEdges(int unused1, int unused2, int count, ColliNode* node, int unusedColor, int attrColor,
                      int unused3);

    LH_ColliObject mHandle;   // +0x3C
    HC_COLLI_OBJECT* mColliData; // +0x44
    Matrix3x4 mMatrix;  // +0x48
    Sphere mBound;    // +0x78
};
}  // namespace atn
#endif  // ATN_COLLIOBJECT_H
