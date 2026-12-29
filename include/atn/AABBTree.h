#pragma once
#ifndef ATN_AABBTREE_H
#define ATN_AABBTREE_H

#include <boost/scoped_ptr.hpp>

#include "atn/AABB.h"
#include "atn/IRender.h"
#include "atn/SimpleArray.h"

namespace atn {

class Frustum;

// Its vtable has the IsShadowVisible and VFunc05 of IRender (0x80046200, 0x800461FC), but the type information at
// 0x80777510 lists no base: the compiler leaves out private bases, so the inheritance is private.
// Member names without a source in their comment are descriptive.
class AABBTree : IRender {
public:
    // Nested names and the scoped_ptr<Node> are in the RSO.
    struct Node {
        // Inlined in AABBTree::Node::AddBox.
        explicit Node(const AABB& area) : mIndex(-1), mArea(area) {
            mAabb.mMax = mAabb.mMin = mArea.GetCenter();
            for (int i = 0; i < 4; i++) {
                mChildren[i] = 0;
            }
        }
        ~Node();  // 0x80045B98

        // 0x80045C88, name descriptive: finds out which nodes can be seen. The children of a node that is hidden are not tested.
        void UpdateVisible(const Frustum& frustum, int* visible) const;
        // 0x80045D7C, name descriptive: finds the smallest node that has the whole box in its area, and makes the nodes on the way.
        Node* AddBox(const AABB& box, int depth);

        int mIndex;          // +0x00, index of the node
        AABB mArea;          // +0x04, a child has a quarter of the area seen from above
        AABB mAabb;          // +0x1C, box around everything in the node
        Node* mChildren[4];  // +0x34
    };

    struct Handle {
        Handle() {}
        Handle(AABBTree* tree, Node* node) : mTree(tree), mNode(node) {}

        AABBTree* mTree;  // +0x00
        Node* mNode;      // +0x04
    };

    AABBTree();
    // Inlined in ModelBase::UpdateVisible; the name is descriptive.
    int IsVisible(const Node* node) const { return mVisible[node->mIndex]; }
    virtual ~AABBTree();
    virtual int GetRenderType() { return 2; }        // 0x8004620C
    virtual void Render(RenderManager* render) {}    // 0x80046208
    virtual void Prerender(RenderManager* render);   // 0x80045A68
    // 0x80045A24, name descriptive: finds the node for a box and makes it if it is missing
    Handle AddBox(const AABB& box);

    boost::scoped_ptr<Node> mRoot;    // +0x04
    atn::SimpleArray<int> mVisible;   // +0x08, visibility of each node by its index, written by AABBTree::Prerender
};

}  // namespace atn

#endif  // ATN_AABBTREE_H
