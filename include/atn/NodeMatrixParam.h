#ifndef ATN_NODEMATRIXPARAM_H
#define ATN_NODEMATRIXPARAM_H

#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "atn/ModelChunk.h"
#include "atn/ModelNodeVariation.h"
#include "atn/MotionBuffer.h"
#include "atn/Quaternion.h"
#include "boost/function.h"

namespace atn {

// What ModelBase::NodeCallback gets besides the matrix of the node (0x8009A5CC). The names are descriptive.
struct ModelNodeCallbackContext {
    const Matrix3x4* mParentMtx;  // +0x00: matrix that the node is relative to
    const Quaternion* mRotation;  // +0x04: rotation of the node
};

// Arguments of the functions that calculate the node matrices, sizeof 0x4C. The class name is descriptive.
// Member names without a source in their comment are descriptive.
struct NodeMatrixParam {
    NodeMatrixParam(const ModelChunk* chunk, Matrix3x4* nodeMtx, const int* remap, ModelBase::NodeCallback callback,
                    const unsigned int* nodes, unsigned int nodeNum)
        : mChunk(chunk), mNodeMtx(nodeMtx), mRemap(remap), mVariationNo(0), mVariations(0), mVariationNum(0),
          mNodeCallback(callback), mNodes(nodes), mNodeNum(nodeNum), mDoneNum(0) {}
    void SetVariations(const ModelNodeVariation* variations, unsigned int num, const short* variationNo) {
        mVariations = variations;
        mVariationNum = num;
        mVariationNo = variationNo;
    }
    void SetAllNodeCallback(ModelBase::NodeCallback callback) { mAllNodeCallback = callback; }

    // Inlined in 0x8009A5CC and 0x8009ADA4, the names are descriptive.
    int GetMatrixNo(const NodeChunk* node) const { return mRemap != 0 ? mRemap[node->mNodeNo] : node->mNodeNo.get(); }
    const ModelNodeVariation* GetVariation(int no) const {
        if (mVariationNum != 0) {
            int variationNo = mVariationNo[no];
            if (variationNo != -1) {
                return &mVariations[variationNo];
            }
        }
        return 0;
    }

    const ModelChunk* mChunk;                                 // +0x00
    Matrix3x4* mNodeMtx;                                      // +0x04
    const int* mRemap;                                        // +0x08
    const short* mVariationNo;                                // +0x0C
    const ModelNodeVariation* mVariations;                    // +0x10
    unsigned int mVariationNum;                               // +0x14
    ModelBase::NodeCallback mNodeCallback;                    // +0x18
    ModelBase::NodeCallback mAllNodeCallback;                 // +0x2C: called for every node (atn::CalcNodeMatrix)
    const unsigned int* mNodes;                               // +0x40
    unsigned int mNodeNum;                                    // +0x44
    unsigned int mDoneNum;                                    // +0x48: number of nodes of mNodes that are done
};

// Matrices that are made from two or three others with weights (MatrixChunk). The second function moves *palette.
// 0x8009A0F8, name descriptive
void CalcBlendPalette(Matrix3x4* palette, const Matrix3x4* matrices, const MatrixWeightT<2>* blends, int count);
// 0x8009A2C0, name descriptive
void CalcBlendPalette(Matrix3x4** palette, const Matrix3x4* matrices, const MatrixWeightT<3>* blends, int count);
// view * nodeMtx * inverseBind for every node; with remap the matrix of node i is nodeMtx[remap[i]].
void CalcPaletteMatrices(Matrix3x4* palette, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, int count,
                         const Matrix3x4* view);  // 0x8009A490, name descriptive
// 0x8009A504, name descriptive
void CalcPaletteMatrices(Matrix3x4* palette, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, const int* remap,
                         int count, const Matrix3x4* view);

// Both calculate the node matrices from the matrix of the model, the second one with a motion.
void CalcNodeMatrices(NodeMatrixParam* param, const Matrix3x4* matrix);  // 0x8009A584, name descriptive
// 0x8009A5A8, name descriptive
void CalcNodeMatrices(NodeMatrixParam* param, const Matrix3x4* matrix, const MotionBuffer* buffer);
// The same for a node, the nodes after it and all below them. The scale of the parent is null if it is 1.
// 0x8009A5CC, name descriptive
void CalcNodeMatrix(NodeMatrixParam* param, int nodeNo, const Matrix3x4* parent, const Matrix3x4* parentScale);
void CalcNodeMatrix(NodeMatrixParam* param, int nodeNo, const MotionBuffer* buffer, const Matrix3x4* parent,
                    const Matrix3x4* parentScale);  // 0x8009ADA4, name descriptive

} // namespace atn

#endif // ATN_NODEMATRIXPARAM_H
