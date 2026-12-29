#pragma once
#ifndef ATN_LAYER2D3D_H
#define ATN_LAYER2D3D_H

#include "atn/Layer3D.h"

namespace atn {

// Layer "2D 3D Object", sizeof 0x5C (allocation in RenderManager::RenderManager). Primary vtable 0x80778F90.
class Layer2D3D : public Layer3D {
public:
    Layer2D3D() : Layer3D("2D 3D Object", -1, -1, 0) {}
    // slot 0 0x800B3938: destructor from the compiler
    virtual void Begin();    // slot 5 0x800B3770, also clears the depth buffer
};

}  // namespace atn

#endif  // ATN_LAYER2D3D_H
