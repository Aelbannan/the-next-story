#pragma once
#ifndef ATN_LAYEROCCLUSIONCPU_H
#define ATN_LAYEROCCLUSIONCPU_H

#include "atn/IRenderLayer.h"
#include "atn/OccluderChunk.h"

namespace atn {

class Frustum;
class Matrix3x4;
class ModelBase;
class Vector3;

// Layer "OcclusionCPU", sizeof 0x30 (allocation in RenderManager::RenderManager). Primary vtable 0x807790B0.
// Member names without a source in their comment are descriptive.
class LayerOcclusionCPU : public IRenderLayer {
public:
    LayerOcclusionCPU();                    // 0x800B3A94
    virtual ~LayerOcclusionCPU();           // slot 0 0x800B3C3C
    virtual void Prepare(RenderCommand* list);  // slot 2 0x800B3F40, resets every level when the list is empty
    virtual void Render(RenderCommand* list);  // slot 3 0x800B3CC8
    virtual void Begin();                   // slot 5 0x800B4054
    virtual void End();                     // slot 6 0x800B4134

    int IsHidden(const AABB& box);  // 0x800B5994, name descriptive: is the box hidden or too small on the screen
    float GetHiddenRate(const AABB& box);  // 0x800B6218, name descriptive: which part of the box is hidden, 0 to 1

private:
    // First and last cell that a polygon covers in one line of the depth map. The name is descriptive.
    struct Span {
        int mStart;  // +0x00
        int mEnd;    // +0x04
    };

    // 0x800B448C, name descriptive: draws the visible parts
    void DrawTree(const OccluderTree* tree, const Frustum* frustum, int nodeNo);
    // 0x800B4694, name descriptive: draws all parts
    void DrawChunk(const ModelBase* model, const OccluderChunk* chunk);
    // 0x800B47AC, name descriptive: draws triangles into the depth map. The arguments: indices and their number, type
    // and fraction bits of the vertices, whether the triangles have to be clipped, matrix to the world (null for none).
    void DrawTriangles(const tns::BE<unsigned short>* indices, int count, int type, int fraction, const unsigned char* vertices,
                       int isClipped, const Matrix3x4* matrix);
    // 0x800B543C, name descriptive: enters an edge into mSpans, offset is 1 to leave the first line out.
    void AddEdge(int x0, int y0, int x1, int y1, int isStart, int offset);
    void DrawPolygon(const Vector3* points, int count);  // 0x800B5528, name descriptive: draws a convex polygon
    // 0x800B64DC, name descriptive: is all of it hidden
    int IsRectHidden(int x0, int y0, int x1, int y1, int level, float depth);
    // 0x800B65B4, name descriptive: which part of it is hidden
    float GetRectHiddenRate(int x0, int y0, int x1, int y1, float depth);

    float* GetDepth(int level) { return mDepth[level]; }

    float* mDepth[5];  // +0x14, square depth maps with sides 32, 16, 8, 4 and 2, filled with 1.0f
    Span* mSpans;      // +0x28, 32 of them in the locked cache (LayerOcclusionCPU::DrawTriangles)
    int mHasOccluder;  // +0x2C, set to 1 when slot 3 found a model, cleared by slot 5
};

}  // namespace atn

#endif  // ATN_LAYEROCCLUSIONCPU_H
