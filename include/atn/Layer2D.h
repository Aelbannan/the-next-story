#pragma once
#ifndef ATN_LAYER2D_H
#define ATN_LAYER2D_H

#include "atn/IRenderLayer.h"

namespace atn {

// Layers "Composite", "2D Effect", "2D Object" and "Debug", sizeof 0x14 (allocations in RenderManager::RenderManager).
// Primary vtable 0x80779048.
class Layer2D : public IRenderLayer {
public:
    explicit Layer2D(const char* name) : IRenderLayer(name, -1, -1) {}
    virtual ~Layer2D() {}                    // slot 0 0x800B2E5C
    virtual void Prepare(RenderCommand* list) {}  // slot 2 0x800B3228
    virtual void Render(RenderCommand* list);  // slot 3 0x800B3464
    virtual void Begin();                    // slot 5 0x800B34C0
    virtual void End();                      // slot 6 0x800B35F4
};

}  // namespace atn

#endif  // ATN_LAYER2D_H
