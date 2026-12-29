#pragma once
#ifndef ATN_RENDERSTATE_H
#define ATN_RENDERSTATE_H

namespace atn {

// Settings of the pixel engine, one member for every StateType (0x80076760). The name is in LastWorld_tools.rso,
// assigned by elimination.
struct StateBlock {
    // Bits of mUpdate. Names descriptive.
    enum { UPDATE_ALPHA = 1, UPDATE_COLOR = 2 };
    unsigned int mAlphaTest : 1;   // 0
    unsigned int mAlphaFunc : 3;   // 1: index of a table of GXCompare values
    unsigned int mAlphaRef : 8;    // 2
    unsigned int mBlend : 1;       // 3
    unsigned int mBlendSrc : 3;    // 4: index of a table of GXBlendFactor values, only 0 to 7
    unsigned int mBlendDst : 3;    // 5
    unsigned int mCullBack : 1;    // 6: index of a table of GXCullMode values: 0 none, 1 back
    unsigned int mFog : 1;         // 7: not used by GraphicsDevice::ApplyRenderStates
    unsigned int mDepthTest : 1;   // 8
    unsigned int mDepthFunc : 3;   // 9
    unsigned int mDepthWrite : 1;  // 10
    unsigned int mUpdate : 2;      // 11: UPDATE_, what is written
    unsigned int mUnused : 4;
};

}  // namespace atn

#endif  // ATN_RENDERSTATE_H
