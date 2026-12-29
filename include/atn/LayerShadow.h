#pragma once
#ifndef ATN_LAYERSHADOW_H
#define ATN_LAYERSHADOW_H

#include "atn/AABB.h"
#include "atn/Camera.h"
#include "atn/Layer3D.h"
#include "atn/Matrix3x4.h"

#include <revolution/GX.h>

namespace atn {

// Layer "Shadow", sizeof 0x500 (allocation in RenderManager::RenderManager). Primary vtable 0x807791A0.
// Member names without a source in their comment are descriptive.
class LayerShadow : public Layer3D {
public:
    LayerShadow();                          // 0x800B6BEC
    virtual ~LayerShadow();                 // slot 0 0x800B955C
    virtual void Prepare(RenderCommand* list);  // slot 2 0x800B79E4
    virtual void Begin();                   // slot 5 0x800B8964
    virtual void End();                     // slot 6 0x800B8F40

    // Inlined in atn::AddDepthShadowStages, AddProjectedShadowStages and AddSimpleShadowStage;
    // the names are descriptive.
    GXTexObj* GetShadowTexture() { return &mShadowTexObj; }
    GXTexObj* GetDepthTexture() { return &mDepthTexObj; }
    const Matrix3x4& GetRampMatrix() const { return mRampMatrix; }
    const Camera& GetCamera() const { return mCamera; }  // inlined in ModelDraw::DrawMesh
    const Matrix3x4& GetDepthMatrix() const { return mDepthMatrix; }

private:
    // 0x800B6C70, name descriptive: the box with its corners moved outwards to multiples of the grid
    AABB AlignToGrid(const AABB& box, float grid) const;
    // 0x800B7090, name descriptive: camera that looks at the box against the direction from outside
    Camera CalcShadowCamera(const AABB& box, const Vector3& direction) const;

    AABB mBounds;                 // +0x05C, volume that is rendered (0x800B808C)
    Camera mCamera;               // +0x074, copy of the camera of the RenderManager
    Camera mShadowCamera;         // +0x268, computed by CalcShadowCamera and copied to +0x318 of the RenderManager
    unsigned char* mShadowBuffer;  // +0x45C, texture memory (0x800B89D4)
    GXTexObj mShadowTexObj;       // +0x460: picture of the shadow, mShadowBuffer (0x800B89E8)
    GXTexObj mDepthTexObj;        // +0x480: depth buffer of the RenderManager (0x800B8A2C)
    Matrix3x4 mRampMatrix;        // +0x4A0: texture matrix for the depth ramp of the RenderManager (0x800B94D4)
    Matrix3x4 mDepthMatrix;       // +0x4D0: texture matrix for the picture of the shadow (0x800B9530)
};

}  // namespace atn

#endif  // ATN_LAYERSHADOW_H
