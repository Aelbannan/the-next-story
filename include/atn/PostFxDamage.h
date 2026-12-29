#pragma once
#ifndef ATN_POSTFXDAMAGE_H
#define ATN_POSTFXDAMAGE_H

#include "atn/IPostFx.h"

namespace atn {

// Draws a blurred and turned picture over the edges of the screen, sizeof 4.
class PostFxDamage : public IPostFx {
public:
    PostFxDamage();  // 0x800ABD84

    virtual void Render(RenderManager* render);  // 0x800ABD94
};

}  // namespace atn

#endif  // ATN_POSTFXDAMAGE_H
