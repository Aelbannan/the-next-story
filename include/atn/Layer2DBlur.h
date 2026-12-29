#pragma once
#ifndef ATN_LAYER2DBLUR_H
#define ATN_LAYER2DBLUR_H

#include "atn/Layer2D.h"

namespace atn {

// Layer "Blur2D", sizeof 0x14 (allocation in RenderManager::RenderManager). Primary vtable 0x80778F30.
class Layer2DBlur : public Layer2D {
public:
    Layer2DBlur();                // 0x800B2E2C
    virtual ~Layer2DBlur() {}     // slot 0 0x800B322C
    virtual void Begin();         // slot 5 0x800B2E9C
    virtual void End();           // slot 6 0x800B2EA0
};

}  // namespace atn

#endif  // ATN_LAYER2DBLUR_H
