#pragma once
#ifndef ATN_LAYERPOST3D_H
#define ATN_LAYERPOST3D_H

#include "atn/Layer3D.h"

namespace atn {

// Layer "3DPost", sizeof 0x5C (allocation in RenderManager::RenderManager). Primary vtable 0x807790E8.
class LayerPost3D : public Layer3D {
public:
    LayerPost3D();              // 0x800B66A4
    virtual ~LayerPost3D() {}   // slot 0 0x800B671C
    virtual void Begin();       // slot 5 0x800B66E0
};

}  // namespace atn

#endif  // ATN_LAYERPOST3D_H
