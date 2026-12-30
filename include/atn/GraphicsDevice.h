#pragma once
#ifndef ATN_GRAPHICSDEVICE_H
#define ATN_GRAPHICSDEVICE_H

#include "atn/CoverageMap.h"
#include "atn/ModelBase.h"
#include "atn/RenderState.h"
#include "atn/Texture.h"

#include <revolution/GX.h>

namespace atn {

class ITextureCacheManager;
class Light;
class Matrix4x4;
struct MaterialChunk;
class Texture;

// First argument of SetRenderState, the member of StateBlock that it sets. The type name is in LastWorld_tools.rso;
// the enumerators are named after the members.
enum StateType {
    STATE_TYPE_ALPHA_TEST = 0,
    STATE_TYPE_ALPHA_FUNC = 1,
    STATE_TYPE_ALPHA_REF = 2,
    STATE_TYPE_BLEND = 3,
    STATE_TYPE_BLEND_SRC = 4,
    STATE_TYPE_BLEND_DST = 5,
    STATE_TYPE_CULL_BACK = 6,
    STATE_TYPE_FOG = 7,
    STATE_TYPE_DEPTH_TEST = 8,
    STATE_TYPE_DEPTH_FUNC = 9,
    STATE_TYPE_DEPTH_WRITE = 10,
    STATE_TYPE_UPDATE = 11,
    STATE_TYPE_NUM = 12,
    STATE_TYPE_MAX = 0x7FFFFFFF
};

// One bit for every StateType whose value has changed. The name is in LastWorld_tools.rso, assigned by elimination.
struct StateDirtyFlags {
    StateDirtyFlags() : mBits(0) {}

    unsigned int mBits : STATE_TYPE_NUM;
    unsigned int mUnused : 20;
};

// Formats of the vertex attributes, sizeof 0x288 (0x80076C44). The name is in LastWorld_tools.rso.
class VertexDescriptor {
public:
    VertexDescriptor();
    VertexDescriptor(const GXVtxDescList* types, const GXVtxAttrFmtList* formats);  // 0x80070E14
    // Inlined in GraphicsDevice::AddVertexDescriptor.
    VertexDescriptor(const VertexDescriptor& other) {
        SetFormats(other.mFormats);
        SetTypes(other.mTypes);
    }

    // Inlined in both constructors, the names are descriptive.
    void SetFormats(const GXVtxAttrFmtList* formats) {
        for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
            mFormats[i] = formats[i];
        }
    }
    void SetTypes(const GXVtxDescList* types) {
        for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
            mTypes[i] = types[i];
        }
    }

    int IsSame(const VertexDescriptor* other) const;  // 0x80071088, name descriptive: are both the same

    GXVtxAttrFmtList mFormats[GX_VA_MAX_ATTR + 1];  // +0x000
    GXVtxDescList mTypes[GX_VA_MAX_ATTR + 1];       // +0x1B0
};

// Sizeof 0x8E8.
// Member names without a source in their comment are descriptive.
class GraphicsDevice {
public:
    // Bits of mMaterialFlags and of the flags of SetMaterialStages and DeferredMeshCommand. Names descriptive, after
    // the stages that they add.
    enum {
        MATERIAL_FLAG_FIXED_COORDS = 1,         // a mesh of several matrices
        MATERIAL_FLAG_DEPTH_SHADOW = 2,
        MATERIAL_FLAG_COVERAGE = 4,
        MATERIAL_FLAG_CLOUDS = 8,
        MATERIAL_FLAG_PROJECTED_SHADOW = 0x10,
        MATERIAL_FLAG_PROJECTION = 0x20,
        MATERIAL_FLAG_SHADOW_LOD = 0x40         // only for the shadow
    };
    static void CreateInstance();          // 0x80071220, name descriptive: creates instance_
    GraphicsDevice();                      // 0x80071274
    int Create(int width, int height);  // 0x800713D4, name descriptive: starts GX and VI, returns 1

    void BeginFrame();               // 0x8007192C, name descriptive: begins a frame, clears it with mClearColor
    void EndFrame();                 // 0x80071AFC, name descriptive
    // Not in the game: shows one of the additional pictures of the setting "frame_rate".
    void ShowPicture();
    bool IsSkippingOddRetrace() const { return mSkipOddRetrace != 0; }
    void SetSkipOddRetrace(int enable);  // 0x80071D60: name descriptive: a picture stays for two retraces
    // 0x80071D68. The name is descriptive, the next one is in LastWorld_tools.rso.
    void SetProjectionMatrixPerspective(const Matrix4x4& matrix);
    void SetProjectionMatrixOrtho(const Matrix4x4& matrix);  // 0x80071D74
    // 0x80071D80, name descriptive: copies the frame buffer to a texture
    void CopyFrameBuffer(Texture* texture);
    void SetDefaultState();  // 0x80071E04: the name is in LastWorld_tools.rso

    // Values for SetBlendMode. Names descriptive, those of the modes of Material that have the same factors
    // (BLEND_ALPHA is that of the modes "Semi").
    enum {
        BLEND_ALPHA = 0,
        BLEND_ADD = 1,
        BLEND_MULTIPLY = 2,
        BLEND_SCREEN = 3,
        BLEND_SUBTRACT = 4,
        BLEND_SUBTRACT2 = 5
    };
    void SetBlendMode(int blend);  // 0x80072914, the names are descriptive
    // 0x80074EC8, name descriptive: sets the texture coordinates and the TEV stages of a material. The flags add stages
    // for shadows (2 and 0x10), the texture of a light (4 and 8) and a projected texture (0x20);
    // 1 keeps the numbers of the coordinates fixed.
    void SetMaterialStages(const MaterialChunk* material, int flags, CoverageMap* coverageMap, CoverageMap* cloudMap,
                           const TextureProjectEffect* projection);

    // Sets the viewport and the scissor box to the whole screen. The name is descriptive.
    void ResetViewport();                                       // 0x80075DEC
    // 0x80075F58, name descriptive: the same for a part of the screen
    void SetViewport(int x, int y, int width, int height);
    void SetScissor(int x, int y, int width, int height);       // 0x800760BC, name descriptive: sets the scissor box
    // 0x800760D0, name descriptive: sets it back to the viewport
    void ResetScissor();
    static int GetPrimitiveNum(int numVertices, int primitive);  // 0x800760E8, name descriptive: number of primitives
    // 0x80076174, name descriptive: vertical filter of the copies
    void SetCopyFilter(int enable);
    // 0x800761A8, name descriptive: applies the states that have changed
    void ApplyRenderStates();
    void SetTexture(int map, const Texture* texture);           // 0x800763C0, name descriptive
    // Loads a texture unless it is already in that map. The name is descriptive.
    void LoadTexObj(const GXTexObj* texture, int map);          // 0x800763FC
    // 0x8007642C, name descriptive: loads a light, with a highlight for 0
    void SetLight(int index, const Light* light);
    void SetRenderState(StateType type, int value);             // 0x80076760
    void SetRenderStates(const StateBlock& state);              // 0x80076A28, name descriptive: sets all states at once

    void SetVertexDescriptor(const VertexDescriptor* descriptor);  // 0x80076BE4, name descriptive
    // 0x80076C44, name descriptive: adds a copy, returns its number
    int AddVertexDescriptor(const VertexDescriptor& descriptor);
    void ReleaseVertexDescriptor(int index);                    // 0x80076F88, name descriptive: gives it back
    float GetAspect() const;  // 0x80076FF8: corrected for 4:3 and 16:9; the name is in LastWorld_tools.rso

    // Test, function and writing of the depth. Inlined in DrawHelper::ComDrawLine::Render to 0x800685E4,
    // the name is descriptive.
    void SetZMode(int test, int function, bool write) {
        SetRenderState(STATE_TYPE_DEPTH_TEST, test);
        SetRenderState(STATE_TYPE_DEPTH_FUNC, function);
        SetRenderState(STATE_TYPE_DEPTH_WRITE, write);
    }

    // Factors of the blending. Inlined in eff::DrawModelsAndStrips, the name is descriptive.
    void SetBlend(int src, int dst) {
        SetRenderState(STATE_TYPE_BLEND_SRC, src);
        SetRenderState(STATE_TYPE_BLEND_DST, dst);
    }

    // Weak functions in the game: small functions inline them, large ones call them. The names are descriptive.
    // 0x803D71C4, name in LastWorld_tools.rso, assigned by elimination
    static GraphicsDevice* Order() { return instance_; }
    int GetWidth() const { return mWidth; }                               // 0x804A9E84
    int GetHeight() const { return mHeight; }                             // 0x804A9E8C
    int IsWide() const { return mIsWide; }  // inlined in NewTitleTask::Draw, the name is descriptive
    // Two more functions with the code of GetWidth and GetHeight; MiniMapTask::RenderWholeMap calls both kinds.
    int GetScreenWidth() const { return mWidth; }                         // 0x803D71BC
    int GetScreenHeight() const { return mHeight; }                       // 0x803D71CC
    // 0x804ABF28, name descriptive
    void SetBlendEnabled(int enable) { SetRenderState(STATE_TYPE_BLEND, enable); }

    // Inlined in LayerPostFx::Begin, the names are descriptive.
    const Vector2& GetOffset() const { return mOffset; }
    void SetOffset(const Vector2& offset) { mOffset = offset; }

    static GraphicsDevice* instance_;  // 0x8087EEE0

private:
    // The name is in LastWorld_tools.rso, the members are descriptive.
    struct VertexDescriptorHandle {
        VertexDescriptorHandle() : mDescriptor(0), mCount(0) {}

        VertexDescriptor* mDescriptor;  // +0x00: owned
        int mCount;                     // +0x04: number of users
    };

    static void OnBreakPoint();  // 0x80072BDC, name descriptive: the GPU has reached the end of a frame
    static void OnPreRetrace(u32 count);  // 0x80072D74, name descriptive: called before a retrace
    static void OnPostRetrace(u32 count);  // 0x80072E08, name descriptive: called after a retrace
    // 0x80076FD4, name descriptive: asks mTextureCache
    static GXTexRegion* GetTexRegion(const GXTexObj* texture, GXTexMapID map);

    // Inlined in GraphicsDevice::Create (register use), the name is that of the same part of DEMOInit in the SDK.
    void InitGX();
    void SetBlendFactors(int src, int dst);  // inlined in GraphicsDevice::SetBlendMode, the name is descriptive
    void SetTextureCache(ITextureCacheManager* textureCache);  // inlined in SetDefaultState, the name is descriptive

public:
    GXRenderModeObj mRenderMode;  // +0x00
    int mWidth;                   // +0x3C: size of the frame buffer (MapTask::MapTask)
    int mHeight;                  // +0x40
    int mIsWide;                  // +0x44: 16:9 picture (0x800BE0A0, 0x804A5E40), the name is descriptive
    unsigned int mClearColor;     // +0x48: 0xAARRGGBB (0x800BE3E0)
    unsigned int mClearDepth;     // +0x4C
    GXFifoObj* mFifo;             // +0x50
    unsigned char* mFifoBuffer;   // +0x54
    Vector2 mOffset;              // +0x58: added to the viewport and the scissor box; nothing sets it to more than 0
    int mViewportX;               // +0x60
    int mViewportY;               // +0x64
    int mViewportWidth;           // +0x68
    int mViewportHeight;          // +0x6C
    unsigned char* mFrameBuffers[2];       // +0x70
    unsigned char* mDrawBuffer;            // +0x78: gets the next picture
    unsigned char* mDisplayBuffer;         // +0x7C: is on the screen
    const GXTexObj* mTextures[GX_MAX_TEXMAP];  // +0x80: loaded textures
    const Light* mLights[8];             // +0xA0: loaded lights
    const MaterialChunk* mMaterial;      // +0xC0: arguments of the last call of GraphicsDevice::SetMaterialStages
    int mMaterialFlags;                  // +0xC4
    const TextureProjectEffect* mProjection;  // +0xC8
    int mSkipOddRetrace;                 // +0xCC: a picture stays for two retraces
    StateBlock mState;                   // +0xD0
    StateBlock mOldState;                // +0xD4: states that GX has
    StateDirtyFlags mChanged;            // +0xD8
    const VertexDescriptor* mDescriptor;     // +0xDC: the last one that was set
    VertexDescriptorHandle mDescriptors[0x100];  // +0xE0
    ITextureCacheManager* mTextureCache;         // +0x8E0: null for the one of GX
    GXTexRegionCallback mOldCallback;            // +0x8E4: the one of GX
};

}  // namespace atn

#endif  // ATN_GRAPHICSDEVICE_H
