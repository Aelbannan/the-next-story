#pragma once
#ifndef ATN_LAYERZPREPASS_H
#define ATN_LAYERZPREPASS_H

#include "atn/Layer3D.h"

namespace atn {

// Layer "ZPrePass", sizeof 0x5C (allocation in RenderManager::RenderManager). Primary vtable 0x80778FD0.
class LayerZPrePass : public Layer3D {
public:
    LayerZPrePass() : Layer3D("ZPrePass", -1, -1, 1) {}
    // slot 0 0x800B38F8: destructor from the compiler
    virtual void Begin();        // slot 5 0x800B365C
    virtual void End();          // slot 6 0x800B375C
};

}  // namespace atn

#endif  // ATN_LAYERZPREPASS_H
