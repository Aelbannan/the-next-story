#pragma once
#ifndef ATN_COLLITREE_H
#define ATN_COLLITREE_H
#include "atn/ColliBase.h"
#include "atn/LH_ColliTree.h"
#include "atn/Matrix3x4.h"

struct HC_COLLI_OCT_TREE_IMAGE;

namespace atn {
struct ColliTreeNode;

class ColliTree : public ColliBase {
public:
    ColliTree();
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    virtual void Draw(int unused1, int color, int attrColor, int unused2);

    void LoadRequest(const char* name);
    int IsLoading();
    // 0x80059240, name descriptive: draws the edges, returns the vertex count
    int DrawEdges(int color, int attrColor, int unused);
    void InitGrid(ColliVec* grid);  // 0x80058EE4, name descriptive, called for the active trees by 0x8004D124

private:
    // 0x80059264, name descriptive
    int DrawNodeEdges(int unused1, int unused2, int count, ColliTreeNode* node, int unusedColor, int attrColor,
                      int unused3);

    LH_ColliTree mHandle;   // +0x3C
    // Inlined in ColliTree::InitGrid, the name is descriptive.
    HC_COLLI_OCT_TREE_IMAGE* GetData() const { return mColliData; }
    HC_COLLI_OCT_TREE_IMAGE* mColliData; // +0x44
    Matrix3x4 mMatrix;    // +0x48
};
}  // namespace atn
#endif  // ATN_COLLITREE_H
