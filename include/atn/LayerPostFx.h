#pragma once
#ifndef ATN_LAYERPOSTFX_H
#define ATN_LAYERPOSTFX_H

#include "atn/IRenderLayer.h"
#include "atn/Vector2.h"

namespace atn {

// Layer "PostFX" (two instances), sizeof 0x1C (allocations in RenderManager::RenderManager). Primary vtable 0x80779128.
// Member names without a source in their comment are descriptive.
class LayerPostFx : public IRenderLayer {
public:
    LayerPostFx();                            // 0x800B675C
    virtual ~LayerPostFx() {}                 // slot 0 0x800B687C
    virtual void Prepare(RenderCommand* list) {}  // slot 2 0x800B6878
    virtual void Render(RenderCommand* list);  // slot 3 0x800B678C
    virtual void Begin();                     // slot 5 0x800B67F8
    virtual void End();                       // slot 6 0x800B6860

private:
    Vector2 mSavedOffset;  // +0x14, saved copy of the GraphicsDevice member at +0x58; slot 6 restores it
};

}  // namespace atn

#endif  // ATN_LAYERPOSTFX_H
