#pragma once
#ifndef ATN_IRENDER_H
#define ATN_IRENDER_H

namespace atn {

class AABB;
class Frustum;
class Matrix3x4;
class RenderManager;
class Vector3;

class IRender {
public:
    virtual ~IRender() {}
    // 0: model, 1: model instance, 2: anything else. The name is descriptive.
    // Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
    virtual int GetRenderType() { return 2; }
    virtual void Render(RenderManager* render) = 0;
    // Visibility test (LayerShadow::Prepare and ModelBase 0x8008FA24): the second argument is a position, the
    // third the frustum tested by Frustum::IsInside, the last an optional output box. The first type is inferred.
    // name descriptive
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
        return 1;
    }
    virtual void Prerender(RenderManager* render) {}  // name descriptive
    virtual void VFunc05() {}
};

}  // namespace atn

#endif  // ATN_IRENDER_H
