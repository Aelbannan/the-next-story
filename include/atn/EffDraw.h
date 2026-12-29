#pragma once
#ifndef ATN_EFFDRAW_H
#define ATN_EFFDRAW_H

#include "atn/Color.h"
#include "atn/Matrix3x4.h"
#include "atn/Vector3.h"

namespace atn {

class ModelBase;
class Scene;
class Texture;

namespace eff {

class NB_EFF_DIRECTOR;

// Corner of a rectangle or of a trail, sizeof 0x14. The name is descriptive.
struct Vertex {
    Vector3 mPosition;  // +0x00
    float mU;           // +0x0C
    float mV;           // +0x10
};

// What the flags of the strips and the models mean. The names are descriptive.
enum DrawFlag {
    DRAW_NO_LIGHT = 0x4,
    DRAW_NO_DEPTH_WRITE = 0x8,
    DRAW_FOG = 0x10,
    DRAW_NO_DEPTH_TEST = 0x80,
    DRAW_BLEND_ADD = 0x100,  // named after the modes of Material and of GraphicsDevice::SetBlendMode that they give
    DRAW_BLEND_MULTIPLY = 0x200,
    DRAW_BLEND_SUBTRACT = 0x400,
    DRAW_BLEND_SCREEN = 0x800,
    DRAW_BLEND_SUBTRACT2 = 0x1000,
    DRAW_BLEND_MASK = 0x1F00,
    DRAW_FIRST = 0x10000,      // drawn before all the others
    DRAW_LAST = 0x20000,       // drawn after all the others
    DRAW_WARP = 0x40000,       // moves the picture behind it
    DRAW_BLUR = 0x80000,       // blurs the picture behind it, away from its center
    DRAW_TEXTURE2 = 0x200000,
    DRAW_FADE_NEAR = 0x400000,  // fades out close to the camera
    DRAW_FADE_FAR = 0x800000    // begins to do so six times as far away
};

// Common part of the strips and the models: both use the same lists. The name is descriptive.
struct DrawItem {
    DrawItem() : mDepth(0.0f), mNext(0), mFlags(0) {}

    float mDepth;         // +0x00: z in the space of the camera
    DrawItem* mNext;      // +0x04
    unsigned int mFlags;  // +0x08: DrawFlag
};

// Strip of triangles that waits to be drawn, sizeof 0x70, constructor 0x80234C24. The name is descriptive.
struct DrawStrip : DrawItem {
    DrawStrip() : mTexture(0), mTexture2(0), mVertices(0), mVertexNum(0), mUnk38(0.0f), mScene(0) {}

    const Texture* mTexture;  // +0x0C
    const Texture* mTexture2;  // +0x10
    const Vertex* mVertices;  // +0x14
    int mVertexNum;           // +0x18
    Color mColor;             // +0x1C
    Vector3 mCenter;          // +0x2C
    float mUnk38;             // +0x38, never read
    Matrix3x4 mView;          // +0x3C
    const Scene* mScene;      // +0x6C
};

// Model that waits to be drawn, sizeof 0x5C, constructor 0x80234C54. The name is descriptive.
struct DrawModel : DrawItem {
    DrawModel() : mModel(0), mColor(0.0f, 0.0f, 0.0f, 0.0f), mScene(0) {}

    ModelBase* mModel;       // +0x0C
    Matrix3x4 mMatrix;       // +0x10
    Color mColor;            // +0x40
    float mTextureTrans[2];  // +0x50: arguments of ModelBase::SetTextureTrans
    Scene* mScene;           // +0x58
};

// Drawing lists of the effects. The names are descriptive.
// Creates the lists. The number of the vertices is eight for every strip if it is negative.
void CreateDrawLists(int stripNum, int modelNum, int screenNum, int vertexNum);  // 0x80234A8C, name descriptive
// Reserves vertices, 0 if there are not enough left.
Vertex* AllocVertices(int num);  // 0x80234C84, name descriptive
// Draws the models and the strips.
void DrawModelsAndStrips();  // 0x80234CD8, name descriptive
// Draws the strips that change the picture behind them.
void DrawScreenStrips();  // 0x80235BF8, name descriptive
// Advances the effects.
void UpdateEffects(NB_EFF_DIRECTOR* director, float step);  // 0x8023686C, name descriptive
// Draws the effects.
void DrawEffects(NB_EFF_DIRECTOR* director, int drawGroup);  // 0x802368B0, name descriptive
// Sends a strip to GX. A normal, if wanted, lies between the direction to the camera and the one away from the center.
// 0x80236938, name descriptive
void SendStrip(int num, const Vertex* vertices, const Color* color, const Vector3* center, int hasNormal);
// Adds a strip of vertices.
void AddStrip(int num, const Vertex* vertices, const Texture* texture, const Texture* texture2,
              const Color* color, unsigned int flags, float arg6, int billboard, const Matrix3x4* view,
              const Scene* scene);  // 0x80236B84, name descriptive
// Adds a model.
void AddModel(const Matrix3x4* matrix, ModelBase* model, const Color* color, unsigned int flags,
              const float* textureTrans, const Matrix3x4* view, Scene* scene);  // 0x80236FFC, name descriptive

}  // namespace eff
}  // namespace atn

#endif  // ATN_EFFDRAW_H
