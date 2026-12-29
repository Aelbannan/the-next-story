#include "atn/NodeMatrixParam.h"

#include <revolution/OS.h>

#include "atn/MatrixUtil.h"
#include "atn/MathConstant.h"

// Calculates the matrices of the nodes of a model and those of its vertices. The names of the file and of everything in
// it but the addresses are descriptive.

namespace atn {

// Sums of two or three weighted matrices. Inline asm: the original loads whole matrices as pairs with the update forms
// and scales them with ps_muls0, which the compiler does not make from C++.
// 0x80099F74
asm void BlendMatricesPS(register const MatrixWeightT<2>* blend, register const Matrix3x4* matrices,
                         register Matrix3x4* out, register int count) {
    nofralloc
    mtctr count
    subi out, out, 8
loop:
    lwz r7, 0x4(blend)
    lwz r8, 0xc(blend)
    lfs f0, 0x8(blend)
    lfs f1, 0x10(blend)
    mulli r7, r7, 0x30
    mulli r8, r8, 0x30
    psq_lux f2, r7, matrices, 0, 0
    psq_lu f3, 8(r7), 0, 0
    psq_lu f4, 8(r7), 0, 0
    psq_lu f5, 8(r7), 0, 0
    psq_lu f6, 8(r7), 0, 0
    psq_lu f7, 8(r7), 0, 0
    psq_lux f8, r8, matrices, 0, 0
    psq_lu f9, 8(r8), 0, 0
    psq_lu f10, 8(r8), 0, 0
    psq_lu f11, 8(r8), 0, 0
    psq_lu f12, 8(r8), 0, 0
    psq_lu f13, 8(r8), 0, 0
    ps_muls0 f2, f2, f0
    ps_muls0 f3, f3, f0
    ps_muls0 f4, f4, f0
    ps_muls0 f5, f5, f0
    ps_muls0 f6, f6, f0
    ps_muls0 f7, f7, f0
    ps_madds0 f2, f8, f1, f2
    ps_madds0 f3, f9, f1, f3
    ps_madds0 f4, f10, f1, f4
    ps_madds0 f5, f11, f1, f5
    ps_madds0 f6, f12, f1, f6
    ps_madds0 f7, f13, f1, f7
    psq_stu f2, 8(out), 0, 0
    psq_stu f3, 8(out), 0, 0
    psq_stu f4, 8(out), 0, 0
    psq_stu f5, 8(out), 0, 0
    psq_stu f6, 8(out), 0, 0
    psq_stu f7, 8(out), 0, 0
    addi blend, blend, 0x14
    bdnz loop
    blr
}

// 0x8009A018
asm void BlendMatricesPS(register const MatrixWeightT<3>* blend, register const Matrix3x4* matrices,
                         register Matrix3x4* out, register int count) {
    nofralloc
    mtctr count
    subi out, out, 8
loop:
    lwz r7, 0x4(blend)
    lwz r8, 0xc(blend)
    lfs f0, 0x8(blend)
    lfs f1, 0x10(blend)
    mulli r7, r7, 0x30
    mulli r8, r8, 0x30
    psq_lux f2, r7, matrices, 0, 0
    psq_lu f3, 8(r7), 0, 0
    psq_lu f4, 8(r7), 0, 0
    psq_lu f5, 8(r7), 0, 0
    psq_lu f6, 8(r7), 0, 0
    psq_lu f7, 8(r7), 0, 0
    psq_lux f8, r8, matrices, 0, 0
    psq_lu f9, 8(r8), 0, 0
    psq_lu f10, 8(r8), 0, 0
    psq_lu f11, 8(r8), 0, 0
    psq_lu f12, 8(r8), 0, 0
    psq_lu f13, 8(r8), 0, 0
    ps_muls0 f2, f2, f0
    ps_muls0 f3, f3, f0
    ps_muls0 f4, f4, f0
    ps_muls0 f5, f5, f0
    ps_muls0 f6, f6, f0
    ps_muls0 f7, f7, f0
    ps_madds0 f2, f8, f1, f2
    ps_madds0 f3, f9, f1, f3
    ps_madds0 f4, f10, f1, f4
    ps_madds0 f5, f11, f1, f5
    ps_madds0 f6, f12, f1, f6
    ps_madds0 f7, f13, f1, f7
    lwz r8, 0x14(blend)
    lfs f1, 0x18(blend)
    mulli r8, r8, 0x30
    psq_lux f8, r8, matrices, 0, 0
    psq_lu f9, 8(r8), 0, 0
    psq_lu f10, 8(r8), 0, 0
    psq_lu f11, 8(r8), 0, 0
    psq_lu f12, 8(r8), 0, 0
    psq_lu f13, 8(r8), 0, 0
    ps_madds0 f2, f8, f1, f2
    ps_madds0 f3, f9, f1, f3
    ps_madds0 f4, f10, f1, f4
    ps_madds0 f5, f11, f1, f5
    ps_madds0 f6, f12, f1, f6
    ps_madds0 f7, f13, f1, f7
    psq_stu f2, 8(out), 0, 0
    psq_stu f3, 8(out), 0, 0
    psq_stu f4, 8(out), 0, 0
    psq_stu f5, 8(out), 0, 0
    psq_stu f6, 8(out), 0, 0
    psq_stu f7, 8(out), 0, 0
    addi blend, blend, 0x1c
    bdnz loop
    blr
}

// Reads the blends through two buffers in the locked cache: one is filled while the other is in use.
template <int Num>
class BlendReader {
public:
    enum { BATCH = 32, BUFFER_SIZE = BATCH * sizeof(MatrixWeightT<Num>) + 32 };

    BlendReader(const MatrixWeightT<Num>* blends, int count) : mSource(blends), mCount(count), mIndex(0) {
        mBuffers[0] = (MatrixWeightT<Num>*)(OS_CACHE_BASE + 0x1800);
        mBuffers[1] = (MatrixWeightT<Num>*)(OS_CACHE_BASE + 0x1800 + BUFFER_SIZE);
    }

    // Starts the next transfer and returns the number of its blocks.
    unsigned int Load() {
        int count = mCount < BATCH ? mCount : BATCH;
        if (count != 0) {
            mOffsets[mIndex] = (unsigned int)mSource & 31;
            const char* source = (const char*)mSource;
            unsigned int blocks =
                LCLoadData(mBuffers[mIndex], source - mOffsets[mIndex], count * sizeof(MatrixWeightT<Num>));
            mSource += count;
            mCount -= count;
            return blocks;
        }
        return 0;
    }
    // The buffer that was filled last; the other one is the next to be filled.
    // BUG: the offset is in bytes but counts as elements here (mulli at 0x8009A1F8), so it is only right if it is 0.
    const MatrixWeightT<Num>* Swap() {
        MatrixWeightT<Num>* blends = mBuffers[mIndex] + mOffsets[mIndex];
        mIndex = (mIndex + 1) % 2;
        return blends;
    }

private:
    const MatrixWeightT<Num>* mSource;
    int mCount;
    int mIndex;
    MatrixWeightT<Num>* mBuffers[2];
    int mOffsets[2];
};

// 0x8009A0F8
void CalcBlendPalette(Matrix3x4* palette, const Matrix3x4* matrices, const MatrixWeightT<2>* blends, int count) {
    if (count == 0) {
        return;
    }
    BlendReader<2> reader(blends, count);
    reader.Load();
    unsigned int blocks = 0;
    do {
        int num = count > BlendReader<2>::BATCH ? BlendReader<2>::BATCH : count;
        const MatrixWeightT<2>* batch = reader.Swap();
        blocks += reader.Load();
        LCQueueWait(blocks);
        blocks = 0;
        BlendMatricesPS(batch, matrices, palette, num);
        palette += num;
        count -= num;
    } while (count > 0);
}

// 0x8009A2C0
void CalcBlendPalette(Matrix3x4** palette, const Matrix3x4* matrices, const MatrixWeightT<3>* blends, int count) {
    if (count == 0) {
        return;
    }
    BlendReader<3> reader(blends, count);
    reader.Load();
    unsigned int blocks = 0;
    do {
        int num = count > BlendReader<3>::BATCH ? BlendReader<3>::BATCH : count;
        const MatrixWeightT<3>* batch = reader.Swap();
        blocks += reader.Load();
        LCQueueWait(blocks);
        blocks = 0;
        BlendMatricesPS(batch, matrices, *palette, num);
        *palette += num;
        count -= num;
    } while (count > 0);
}

// 0x8009A490
void CalcPaletteMatrices(Matrix3x4* palette, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, int count,
                         const Matrix3x4* view) {
    const Matrix3x4* bind = inverseBind;
    const Matrix3x4* node = nodeMtx;
    while (count != 0) {
        PSMTXConcat(node->m, bind->m, palette->m);
        PSMTXConcat(view->m, palette->m, palette->m);
        palette++;
        count--;
        bind++;
        node++;
    }
}

// 0x8009A504
void CalcPaletteMatrices(Matrix3x4* palette, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, const int* remap,
                         int count, const Matrix3x4* view) {
    const int* nodeNo = remap;
    const Matrix3x4* bind = inverseBind;
    while (count != 0) {
        PSMTXConcat(nodeMtx[*nodeNo].m, bind->m, palette->m);
        PSMTXConcat(view->m, palette->m, palette->m);
        palette++;
        bind++;
        nodeNo++;
        count--;
    }
}

// 0x8009A584
void CalcNodeMatrices(NodeMatrixParam* param, const Matrix3x4* matrix) {
    if (param->mChunk->mNodeCount > 0) {
        CalcNodeMatrix(param, 0, matrix, 0);
    }
}

// 0x8009A5A8
void CalcNodeMatrices(NodeMatrixParam* param, const Matrix3x4* matrix, const MotionBuffer* buffer) {
    if (param->mChunk->mNodeCount > 0) {
        CalcNodeMatrix(param, 0, buffer, matrix, 0);
    }
}

// ModelNodeVariation::mFlags
enum VariationFlag {
    VARIATION_TRANSLATION = 1,
    VARIATION_ROTATION = 2,
    VARIATION_SCALE = 4,
    VARIATION_NO_MOTION = 8  // the values of the model file instead of those of the motion
};

// MotionBuffer::mFlags: the values that the motion has
enum MotionFlag {
    MOTION_TRANSLATION = 1,
    MOTION_ROTATION = 2,
    MOTION_SCALE = 4
};

static inline Matrix3x4 MakeMatrix(const Quaternion& rotation, const Vector3& translation) {
    Matrix3x4 matrix = QuatMatrix(rotation);
    matrix.SetTranslation(translation);
    return matrix;
}

// 0x8009A5CC
void CalcNodeMatrix(NodeMatrixParam* param, int nodeNo, const Matrix3x4* parent, const Matrix3x4* parentScale) {
    while (nodeNo >= 0) {
        Matrix3x4 scaleMtx;
        const NodeChunk* node = param->mChunk->mNodes[nodeNo];
        int no = param->GetMatrixNo(node);
        Matrix3x4 parentMtx(*parent);
        const ModelNodeVariation* variation = param->GetVariation(no);

        Vector3 translation = node->GetTranslation();
        if (variation != 0 && HasFlag(variation->mFlags, VARIATION_TRANSLATION)) {
            translation += variation->mTranslation;
        }
        if (node->mScaleCompensate == 0) {
            if (parentScale != 0) {
                parentMtx = parentMtx * *parentScale;
            }
        } else if (parentScale != 0) {
            translation.Transform(*parentScale);
        }

        Vector3 angles = node->GetRotation();
        Quaternion rotation;
        if (angles.IsZero()) {
            rotation = constant::QUAT_IDENTITY;
        } else {
            rotation = RotQuaternion(angles);
        }
        if (variation != 0 && HasFlag(variation->mFlags, VARIATION_ROTATION)) {
            rotation *= RotQuaternion(variation->mRotation);
        }

        Matrix3x4 matrix = parentMtx * MakeMatrix(rotation, translation);

        Vector3 scale = node->GetScale();
        if (variation != 0 && HasFlag(variation->mFlags, VARIATION_SCALE)) {
            scale *= variation->mScale;
        }

        // The nodes are in the same order in the list.
        if (param->mNodeCallback) {
            for (unsigned int i = param->mDoneNum; i < param->mNodeNum; i++) {
                if (no == param->mNodes[i]) {
                    ModelNodeCallbackContext context;
                    context.mParentMtx = &parentMtx;
                    context.mRotation = &rotation;
                    param->mNodeCallback(&matrix, *node, context);
                    param->mDoneNum = i + 1;
                    break;
                }
            }
        }

        const Matrix3x4* childScale = 0;
        if (1.0f != scale.x || 1.0f != scale.y || 1.0f != scale.z) {
            scaleMtx = ScaleMatrix(scale);
            childScale = &scaleMtx;
            param->mNodeMtx[no] = matrix * scaleMtx;
        } else {
            param->mNodeMtx[no] = matrix;
        }

        if (node->mChildNo >= 0) {
            CalcNodeMatrix(param, node->mChildNo, &matrix, childScale);
        }
        nodeNo = node->mNextNo;
    }
}

// 0x8009ADA4
void CalcNodeMatrix(NodeMatrixParam* param, int nodeNo, const MotionBuffer* buffer, const Matrix3x4* parent,
                    const Matrix3x4* parentScale) {
    while (nodeNo >= 0) {
        const NodeChunk* node = param->mChunk->mNodes[nodeNo];
        int no = param->GetMatrixNo(node);
        const MotionBuffer* pose = &buffer[no];
        Matrix3x4 parentMtx(*parent);
        const ModelNodeVariation* variation = param->GetVariation(no);

        Vector3 translation = HasFlag(pose->mFlags, MOTION_TRANSLATION) ? pose->mTranslation : node->GetTranslation();
        if (variation != 0) {
            unsigned int flags = variation->mFlags;
            if (HasFlag(flags, VARIATION_NO_MOTION)) {
                translation = node->GetTranslation();
            } else if (HasFlag(flags, VARIATION_TRANSLATION)) {
                translation += variation->mTranslation;
            }
        }
        if (node->mScaleCompensate == 0) {
            if (parentScale != 0) {
                parentMtx = parentMtx * *parentScale;
            }
        } else if (parentScale != 0) {
            translation.Transform(*parentScale);
        }

        Quaternion rotation;
        if (variation != 0) {
            if (HasFlag(pose->mFlags, MOTION_ROTATION) && !HasFlag(variation->mFlags, VARIATION_NO_MOTION)) {
                rotation = pose->mRotation;
            } else {
                Vector3 angles = node->GetRotation();
                if (angles.IsZero()) {
                    rotation = constant::QUAT_IDENTITY;
                } else {
                    rotation = RotQuaternion(angles);
                }
            }
            if (HasFlag(variation->mFlags, VARIATION_ROTATION)) {
                rotation *= RotQuaternion(variation->mRotation);
            }
        } else if (HasFlag(pose->mFlags, MOTION_ROTATION)) {
            rotation = pose->mRotation;
        } else {
            Vector3 angles = node->GetRotation();
            if (angles.IsZero()) {
                rotation = constant::QUAT_IDENTITY;
            } else {
                rotation = RotQuaternion(angles);
            }
        }

        Matrix3x4 matrix = parentMtx * MakeMatrix(rotation, translation);

        Vector3 scale = HasFlag(pose->mFlags, MOTION_SCALE) ? pose->mScale : node->GetScale();
        if (variation != 0) {
            if (HasFlag(variation->mFlags, VARIATION_NO_MOTION)) {
                scale = node->GetScale();
            }
            if (HasFlag(variation->mFlags, VARIATION_SCALE)) {
                scale *= variation->mScale;
            }
        }

        // The nodes are in the same order in the list.
        if (param->mNodeCallback) {
            for (unsigned int i = param->mDoneNum; i < param->mNodeNum; i++) {
                if (no == param->mNodes[i]) {
                    ModelNodeCallbackContext context;
                    context.mParentMtx = &parentMtx;
                    context.mRotation = &rotation;
                    param->mNodeCallback(&matrix, *node, context);
                    param->mDoneNum = i + 1;
                    break;
                }
            }
        }

        const Matrix3x4* childScale = 0;
        Matrix3x4 scaleMtx;
        if (1.0f != scale.x || 1.0f != scale.y || 1.0f != scale.z) {
            scaleMtx = ScaleMatrix(scale);
            childScale = &scaleMtx;
            param->mNodeMtx[no] = matrix * scaleMtx;
        } else {
            param->mNodeMtx[no] = matrix;
        }

        if (param->mAllNodeCallback) {
            ModelNodeCallbackContext context;
            context.mParentMtx = &parentMtx;
            context.mRotation = &rotation;
            param->mAllNodeCallback(&param->mNodeMtx[no], *node, context);
        }

        if (node->mChildNo >= 0) {
            CalcNodeMatrix(param, node->mChildNo, buffer, &matrix, childScale);
        }
        nodeNo = node->mNextNo;
    }
}

}  // namespace atn
