#pragma once
#ifndef ATN_LAYER3D_H
#define ATN_LAYER3D_H

#include "atn/IRenderLayer.h"
#include "atn/static_vector.h"

namespace atn {

// Layers "3D Outline", "3D Object", "3D Alpha", "Effect" and "3D Debug", sizeof 0x5C (allocations in
// RenderManager::RenderManager). Primary vtable 0x8077906C. The name mFlags is descriptive.
class Layer3D : public IRenderLayer {
public:
    Layer3D(const char* name, int passMask, int flagMask, int flags)
        : IRenderLayer(name, passMask, flagMask), mFlags(flags) {}
    // slot 0 0x800B3878: destructor from the compiler
    virtual void Prepare(RenderCommand* list) {}  // slot 2 0x800B3870
    virtual void Render(RenderCommand* list);  // slot 3 0x800B326C
    virtual void RenderDeferred(RenderCommand* list);  // slot 4 0x800B3328
    virtual void Begin();                     // slot 5 0x800B33A8
    virtual void End();                       // slot 6 0x800B3454

protected:
    int mFlags;                                // +0x14, bit 0 goes to RenderManager::mQueueEnabled (0x800B3430)
    static_vector<RenderCommand*, 16> mDeferred;  // +0x18, entries of depth -1e7 or less: drawn by slot 4
};

}  // namespace atn

#endif  // ATN_LAYER3D_H
