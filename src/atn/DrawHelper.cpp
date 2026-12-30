#include "atn/DrawHelper.h"

#include "MemoryTag.h"
#include "atn/Camera.h"
#include "atn/ColliObject.h"
#include "atn/ColliTree.h"
#include "atn/Color.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "tns/widescreen.hpp"

#include <boost/scoped_array.hpp>
#include <math.h>
#include <revolution/GX.h>
#include <string.h>
#include <wchar.h>

namespace atn {

// Matrix that turns a color into its brightness. The name is descriptive. It stands here because its
// table (0x80731140) comes before all other constants of the file.
static inline void SetLuminanceMatrix(Matrix4x4& matrix, float scale) {
    const float weights[4] = {0.29891199f, 0.58661097f, 0.114478f, 0.0f};
    matrix.m[0][3] = matrix.m[1][3] = matrix.m[2][3] = 0.0f;
    matrix.m[3][3] = 1.0f;
    for (int i = 0; i < 3; i++) {
        matrix.m[0][i] = weights[0] * scale;
        matrix.m[1][i] = weights[1] * scale;
        matrix.m[2][i] = weights[2] * scale;
        matrix.m[3][i] = 0.0f;
    }
}

DrawHelper* DrawHelper::instance_;

void DrawHelper::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_6, "", "", 0) DrawHelper;
    }
}

DrawHelper::~DrawHelper() {
    Font::DeleteInstance();
}

void DrawHelper::Create(int size, const std::string& fontName) {
    mCommands.Create(size);
    Font::CreateInstance();
    Font::instance_->LoadFiles(fontName);
    mWhite.LoadRequestWait("/common/sys_white.texture");
    mGray.LoadRequestWait("/common/sys_gray.texture");
    mFadeTexture.LoadRequestWait("/common/sys_fade.texture");
}

void DrawHelper::DrawD2(float x, float y, float z, float w, float h, unsigned int color, GXTexObj* texture,
                        bool blend) {
    DrawTexture(x, y, z, w, h, 0.0f, 0.0f, 1.0f, 1.0f, color, texture, 1, blend);
}

void DrawHelper::DrawD2(float x, float y, float z, float w, float h, unsigned int color, Texture* texture, bool blend) {
    DrawTexture(x, y, z, w, h, 0.0f, 0.0f, 1.0f, 1.0f, color, texture->GetTexObj(), 1, blend);
}

void DrawHelper::DrawTexture(float x, float y, float z, float w, float h, float left, float top, float right,
                             float bottom, unsigned int color, GXTexObj* texture, int is2D, bool blend) {
    ComDrawTexture* command = mCommands.New<ComDrawTexture>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color, Vector2(left, top));
    vertices[1].Set(positions[1], color, Vector2(right, top));
    vertices[2].Set(positions[2], color, Vector2(right, bottom));
    vertices[3].Set(positions[3], color, Vector2(left, bottom));
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture;
    command->mVertices = vertices;
    command->mBlend = blend;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2UV(float x, float y, float z, float w, float h, float left, float top, float right,
                          float bottom, unsigned int color, Texture* texture, int blendMode, bool blend) {
    if (texture == &mWhite && mLayer != RenderManager::LAYER_3D_OBJECT && mLayer != RenderManager::LAYER_3D_ALPHA &&
        mLayer != RenderManager::LAYER_3D_DEBUG) {
        tns::widescreen::extendRect(x, y, w, h, GraphicsDevice::instance_->GetWidth(),
                                    GraphicsDevice::instance_->GetHeight());
    }
    DrawTextureAdd(x, y, z, w, h, left, top, right, bottom, color, texture->GetTexObj(), blendMode, blend);
}

void DrawHelper::DrawTextureAdd(float x, float y, float z, float w, float h, float left, float top, float right,
                                float bottom, unsigned int color, GXTexObj* texture, int blendMode, bool blend) {
    ComDrawTextureAdd* command = mCommands.New<ComDrawTextureAdd>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color, Vector2(left, top));
    vertices[1].Set(positions[1], color, Vector2(right, top));
    vertices[2].Set(positions[2], color, Vector2(right, bottom));
    vertices[3].Set(positions[3], color, Vector2(left, bottom));
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture;
    command->mVertices = vertices;
    command->mBlend = blend;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mBlendMode = blendMode;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2UVWholeMask(float x, float y, float z, float w, float h, float left, float top, float right,
                                   float bottom, unsigned int color, Texture* texture, Texture* mask) {
    DrawD2UVMask(x, y, z, w, h, left, top, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f, color, texture, mask, 0);
}

void DrawHelper::DrawD2UVMask(float x, float y, float z, float w, float h, float left, float top, float right,
                              float bottom, float maskLeft, float maskTop, float maskRight, float maskBottom,
                              unsigned int color, Texture* texture, Texture* mask, int blendMode) {
    ComDrawTextureMask* command = mCommands.New<ComDrawTextureMask>();
    if (command == 0) {
        return;
    }
    Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color, Vector4(left, top, maskLeft, maskTop));
    vertices[1].Set(positions[1], color, Vector4(right, top, maskRight, maskTop));
    vertices[2].Set(positions[2], color, Vector4(right, bottom, maskRight, maskBottom));
    vertices[3].Set(positions[3], color, Vector4(left, bottom, maskLeft, maskBottom));
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mMask = mask != 0 && mask->IsValid() ? mask->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mBlendMode = blendMode;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawFullScreen(float z, unsigned int color, GXTexObj* texture) {
    float height = GraphicsDevice::instance_->GetHeight();
    float width = GraphicsDevice::instance_->GetWidth();
    // A copy of the frame buffer, which covers the window
    float x = 0.0f, y = 0.0f, w = width, h = height;
    tns::widescreen::extendRect(x, y, w, h, width, height);
    DrawTexture(x, y, z, w, h, 0.0f, 0.0f, 1.0f, 1.0f, color, texture, 1, true);
}

void DrawHelper::DrawD2UVRotate(float x, float y, float z, float w, float h, float angle, float left, float top,
                                float right, float bottom, unsigned int color, Texture* texture, int blendMode,
                                bool blend) {
    DrawTextureRotate(x, y, z, w, h, 0.0f, 0.0f, angle, left, top, right, bottom, color, texture->GetTexObj(),
                      blendMode, blend);
}

void DrawHelper::DrawD2UVRotateMaskCenter(float x, float y, float z, float w, float h, float angle, float left,
                                          float top, float right, float bottom, float maskLeft, float maskTop,
                                          float maskRight, float maskBottom, unsigned int color, Texture* texture,
                                          Texture* mask, int blendMode) {
    DrawD2UVRotateMask(x, y, z, w, h, 0.0f, 0.0f, angle, left, top, right, bottom, maskLeft, maskTop, maskRight,
                       maskBottom, color, texture, mask, blendMode);
}

void DrawHelper::DrawD2UVRotate(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                                float left, float top, float right, float bottom, unsigned int color, Texture* texture,
                                int blendMode, bool blend) {
    DrawTextureRotate(x, y, z, w, h, centerX, centerY, angle, left, top, right, bottom, color, texture->GetTexObj(),
                      blendMode, blend);
}

void DrawHelper::DrawTextureRotate(float x, float y, float z, float w, float h, float centerX, float centerY,
                                   float angle, float left, float top, float right, float bottom, unsigned int color,
                                   GXTexObj* texture, int blendMode, bool blend) {
    ComDrawTextureAdd* command = mCommands.New<ComDrawTextureAdd>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Matrix3x4 rotation = RotMatrix('z', angle);
    Vector3 center(x + centerX, y + centerY, 0.0f);
    w *= 0.5f;
    h *= 0.5f;
    Vector3 positions[4];
    for (int i = 0; i < 4; i++) {
        positions[i].Set(i == 0 || i == 3 ? -w : w, i / 2 ? -h : h, 0.0f);
        positions[i] += Vector3(x, y, 0.0f);
        positions[i] = positions[i] - center;
        positions[i].Transform(rotation);
        positions[i] += center;
        positions[i] = mMatrix * positions[i];
        vertices[i].Set(positions[i], color, Vector2(i == 0 || i == 3 ? left : right, i / 2 ? top : bottom));
    }
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture;
    command->mVertices = vertices;
    command->mBlend = blend;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mBlendMode = blendMode;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2UVRotateMask(float x, float y, float z, float w, float h, float centerX, float centerY,
                                    float angle, float left, float top, float right, float bottom, float maskLeft,
                                    float maskTop, float maskRight, float maskBottom, unsigned int color,
                                    Texture* texture, Texture* mask, int blendMode) {
    ComDrawTextureMask* command = mCommands.New<ComDrawTextureMask>();
    if (command == 0) {
        return;
    }
    Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
    if (vertices == 0) {
        return;
    }
    Matrix3x4 rotation = RotMatrix('z', angle);
    Vector3 center(x + centerX, y + centerY, 0.0f);
    w *= 0.5f;
    h *= 0.5f;
    Vector3 positions[4];
    for (int i = 0; i < 4; i++) {
        positions[i].Set(i == 0 || i == 3 ? -w : w, i / 2 ? -h : h, 0.0f);
        positions[i] += Vector3(x, y, 0.0f);
        positions[i] = positions[i] - center;
        positions[i].Transform(rotation);
        positions[i] += center;
        positions[i].Transform(mMatrix);
        vertices[i].Set(positions[i], color,
                        Vector4(i == 0 || i == 3 ? left : right, i / 2 ? top : bottom,
                                i == 0 || i == 3 ? maskLeft : maskRight, i / 2 ? maskTop : maskBottom));
    }
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mMask = mask != 0 && mask->IsValid() ? mask->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mBlendMode = blendMode;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2MonoUV(float x, float y, float z, float w, float h, float left, float top, float right,
                              float bottom, unsigned int color, Texture* texture) {
    ComDrawTextureMono* command = mCommands.New<ComDrawTextureMono>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color, Vector2(left, top));
    vertices[1].Set(positions[1], color, Vector2(right, top));
    vertices[2].Set(positions[2], color, Vector2(right, bottom));
    vertices[3].Set(positions[3], color, Vector2(left, bottom));
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2MonoUVMask(float x, float y, float z, float w, float h, float left, float top, float right,
                                  float bottom, float maskLeft, float maskTop, float maskRight, float maskBottom,
                                  unsigned int color, Texture* texture, Texture* mask) {
    ComDrawTextureMaskMono* command = mCommands.New<ComDrawTextureMaskMono>();
    if (command == 0) {
        return;
    }
    Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color, Vector4(left, top, maskLeft, maskTop));
    vertices[1].Set(positions[1], color, Vector4(right, top, maskRight, maskTop));
    vertices[2].Set(positions[2], color, Vector4(right, bottom, maskRight, maskBottom));
    vertices[3].Set(positions[3], color, Vector4(left, bottom, maskLeft, maskBottom));
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mMask = mask != 0 && mask->IsValid() ? mask->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2MonoUVRotate(float x, float y, float z, float w, float h, float centerX, float centerY,
                                    float angle, float left, float top, float right, float bottom, unsigned int color,
                                    Texture* texture) {
    ComDrawTextureMono* command = mCommands.New<ComDrawTextureMono>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Matrix3x4 rotation = RotMatrix('z', angle);
    Vector3 center(x + centerX, y + centerY, 0.0f);
    w *= 0.5f;
    h *= 0.5f;
    Vector3 positions[4];
    for (int i = 0; i < 4; i++) {
        positions[i].Set(i == 0 || i == 3 ? -w : w, i / 2 ? -h : h, 0.0f);
        positions[i] += Vector3(x, y, 0.0f);
        positions[i] = positions[i] - center;
        positions[i].Transform(rotation);
        positions[i] += center;
        positions[i] = mMatrix * positions[i];
        vertices[i].Set(positions[i], color, Vector2(i == 0 || i == 3 ? left : right, i / 2 ? top : bottom));
    }
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2MonoUVRotateMask(float x, float y, float z, float w, float h, float centerX, float centerY,
                                        float angle, float left, float top, float right, float bottom, float maskLeft,
                                        float maskTop, float maskRight, float maskBottom, unsigned int color,
                                        Texture* texture, Texture* mask) {
    ComDrawTextureMaskMono* command = mCommands.New<ComDrawTextureMaskMono>();
    if (command == 0) {
        return;
    }
    Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
    if (vertices == 0) {
        return;
    }
    Matrix3x4 rotation = RotMatrix('z', angle);
    Vector3 center(x + centerX, y + centerY, 0.0f);
    w *= 0.5f;
    h *= 0.5f;
    Vector3 positions[4];
    for (int i = 0; i < 4; i++) {
        positions[i].Set(i == 0 || i == 3 ? -w : w, i / 2 ? -h : h, 0.0f);
        positions[i] += Vector3(x, y, 0.0f);
        positions[i] = positions[i] - center;
        positions[i].Transform(rotation);
        positions[i] += center;
        positions[i].Transform(mMatrix);
        vertices[i].Set(positions[i], color,
                        Vector4(i == 0 || i == 3 ? left : right, i / 2 ? top : bottom,
                                i == 0 || i == 3 ? maskLeft : maskRight, i / 2 ? maskTop : maskBottom));
    }
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mTexture = texture != 0 && texture->IsValid() ? texture->GetTexObj() : 0;
    command->mMask = mask != 0 && mask->IsValid() ? mask->GetTexObj() : 0;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2Rect(float x, float y, float z, float w, float h, unsigned int color) {
    if (mLayer != RenderManager::LAYER_3D_OBJECT && mLayer != RenderManager::LAYER_3D_ALPHA &&
        mLayer != RenderManager::LAYER_3D_DEBUG) {
        tns::widescreen::extendRect(x, y, w, h, GraphicsDevice::instance_->GetWidth(),
                                    GraphicsDevice::instance_->GetHeight());
    }
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[4];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    vertices[0].Set(positions[0], color);
    vertices[1].Set(positions[1], color);
    vertices[2].Set(positions[2], color);
    vertices[3].Set(positions[3], color);
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mPrimitive = GX_QUADS;
    command->mNumPrimitives = 2;
    command->mNumVertices = 4;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2LineRect(float x, float y, float z, float w, float h, unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(5);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[5];
    positions[0] = mMatrix * Vector3(x, y, 0.0f);
    positions[1] = mMatrix * Vector3(x + w, y, 0.0f);
    positions[2] = mMatrix * Vector3(x + w, y + h, 0.0f);
    positions[3] = mMatrix * Vector3(x, y + h, 0.0f);
    positions[4] = mMatrix * Vector3(x, y, 0.0f);
    vertices[0].Set(positions[0], color);
    vertices[1].Set(positions[1], color);
    vertices[2].Set(positions[2], color);
    vertices[3].Set(positions[3], color);
    vertices[4].Set(positions[4], color);
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = 4;
    command->mNumVertices = 5;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawD2Line(float startX, float startY, float endX, float endY, float z, unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(2);
    if (vertices == 0) {
        return;
    }
    Vector3 positions[2];
    positions[0] = mMatrix * Vector3(startX, startY, 0.0f);
    positions[1] = mMatrix * Vector3(endX, endY, 0.0f);
    vertices[0].Set(positions[0], color);
    vertices[1].Set(positions[1], color);
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = 1;
    command->mNumVertices = 2;
    command->mVertices = vertices;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawFont(float x, float y, float z, float w, float h, const char* text, unsigned int color,
                          bool proportional, int lang, float spacing, bool add) {
    wchar_t* buffer = mTextBuffer;
    unsigned int length = strlen(text) + 1;
    boost::scoped_array<wchar_t> longBuffer;
    if (length >= ARRAY_SIZE(mTextBuffer)) {
        longBuffer.reset(new (MEMORY_TAG_6, "", "", 0) wchar_t[length]);
        buffer = longBuffer.get();
    }
    Font::instance_->ConvertUnicode(buffer, text, length);
    DrawFontU(x, y, z, w, h, buffer, color, proportional, lang, spacing, add, 0, 0.0f, 0.0f, 0xFF000000);
}

void DrawHelper::DrawFontU(float x, float y, float z, float w, float h, const wchar_t* text, unsigned int color,
                           bool proportional, int lang, float spacing, bool add, int shadowKind, float shadowOffsetX,
                           float shadowOffsetY, unsigned int shadowColor) {
    ComDrawFont* command = mCommands.New<ComDrawFont>();
    if (command == 0) {
        return;
    }
    wchar_t* buffer = mCommands.NewArray<wchar_t>(wcslen(text) + 1);
    if (buffer == 0) {
        return;
    }
    wcscpy(buffer, text);
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mText = buffer;
    command->mLang = lang;
    command->mFlags = 0;
    if (proportional) {
        command->mFlags |= Font::DRAW_PROPORTIONAL;
    }
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mFlags |= Font::DRAW_3D;
    }
    command->mX = x;
    command->mY = y;
    command->mWidth = w;
    command->mHeight = h;
    command->mColor = color;
    command->mSpacing = spacing;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mAdd = add;
    command->mMatrix = is2D == 1 ? mTextMatrix : mMatrix;
    command->mShadowKind = shadowKind;
    command->mShadowOffset = Vector2(shadowOffsetX, shadowOffsetY);
    command->mShadowColor = shadowColor;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawFontSideFade(float x, float y, float z, float w, float h, const wchar_t* text, unsigned int color,
                                  bool proportional, int lang, float spacing, bool add, int shadowKind,
                                  float shadowOffsetX, float shadowOffsetY, unsigned int shadowColor, float left,
                                  float width, float fade) {
    ComDrawFontSideFade* command = mCommands.New<ComDrawFontSideFade>();
    if (command == 0) {
        return;
    }
    wchar_t* buffer = mCommands.NewArray<wchar_t>(wcslen(text) + 1);
    if (buffer == 0) {
        return;
    }
    wcscpy(buffer, text);
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mText = buffer;
    command->mLang = lang;
    command->mFlags = 0;
    if (proportional) {
        command->mFlags |= Font::DRAW_PROPORTIONAL;
    }
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mFlags |= Font::DRAW_3D;
    }
    command->mX = x;
    command->mY = y;
    command->mWidth = w;
    command->mHeight = h;
    command->mColor = color;
    command->mSpacing = spacing;
    if (is2D == 1 || mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    } else {
        command->mZWrite = true;
    }
    command->mAdd = add;
    command->mMatrix = is2D == 1 ? mTextMatrix : mMatrix;
    command->mShadowKind = shadowKind;
    command->mShadowOffset = Vector2(shadowOffsetX, shadowOffsetY);
    command->mShadowColor = shadowColor;
    command->mLeft = left;
    command->mAreaWidth = width;
    command->mFade = fade;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawWindow(float x, float y, float z, float w, float h, float marginX, float marginY, float scaleX,
                            float scaleY, unsigned int color, Texture* corner, Texture* side, int blendMode) {
    ComDrawWindow* command = mCommands.New<ComDrawWindow>();
    if (command == 0) {
        return;
    }
    w -= 2.0f * marginX;
    h -= 2.0f * marginY;
    x += marginX;
    y += marginY;
    float textureWidth = (int)GXGetTexObjWidth(corner->GetTexObj());
    float textureHeight = (int)GXGetTexObjHeight(corner->GetTexObj());
    // The corners are never larger than half of the window.
    float cornerWidth = w / fabsf(w) * MIN(fabsf(w / 2.0f), textureWidth * scaleX);
    float cornerHeight = h / fabsf(h) * MIN(fabsf(h / 2.0f), textureHeight * scaleY);
    float sideWidth = w - 2.0f * cornerWidth;
    float sideHeight = h - 2.0f * cornerHeight;

    Vector2 cornerPos[4];
    cornerPos[0].Set(x, y);
    cornerPos[1].Set(x + (w - cornerWidth), y);
    cornerPos[2].Set(x + (w - cornerWidth), y + (h - cornerHeight));
    cornerPos[3].Set(x, y + (h - cornerHeight));
    Vector4 cornerUv[4];
    cornerUv[0] = Vector4(0.0f, 0.0f, 1.0f, 1.0f);
    cornerUv[1] = Vector4(1.0f, 0.0f, 0.0f, 1.0f);
    cornerUv[2] = Vector4(1.0f, 1.0f, 0.0f, 0.0f);
    cornerUv[3] = Vector4(0.0f, 1.0f, 1.0f, 0.0f);
    Vector3 position;
    for (int i = 0; i < 4; i++) {
        Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
        if (vertices == 0) {
            return;
        }
        position = mMatrix * Vector3(cornerPos[i].x, cornerPos[i].y, 0.0f);
        vertices[0].Set(position, color, Vector4(0.0f, 0.0f, cornerUv[i].x, cornerUv[i].y));
        position = mMatrix * Vector3(cornerPos[i].x + cornerWidth, cornerPos[i].y, 0.0f);
        vertices[1].Set(position, color, Vector4(1.0f, 0.0f, cornerUv[i].z, cornerUv[i].y));
        position = mMatrix * Vector3(cornerPos[i].x + cornerWidth, cornerPos[i].y + cornerHeight, 0.0f);
        vertices[2].Set(position, color, Vector4(1.0f, 1.0f, cornerUv[i].z, cornerUv[i].w));
        position = mMatrix * Vector3(cornerPos[i].x, cornerPos[i].y + cornerHeight, 0.0f);
        vertices[3].Set(position, color, Vector4(0.0f, 1.0f, cornerUv[i].x, cornerUv[i].w));
        command->mVertices[i] = vertices;
    }

    // Center and size of the sides; every second one is turned by 90 degrees. The sides are a little longer than the
    // gap, so that they overlap the corners.
    Vector3 sidePos[4];
    Vector3 sideSize[4];
    float overlapX = 0.001f * cornerWidth;
    float overlapY = 0.001f * cornerHeight;
    // First the upper left corner of each side, then half of its size is added. The two steps are inferred from the
    // registers.
    sidePos[0].x = x + cornerWidth;
    sidePos[0].y = y;
    sidePos[1].x = x + (w - cornerWidth);
    sidePos[1].y = y + cornerHeight;
    sidePos[2].x = x + cornerWidth;
    sidePos[2].y = y + (h - cornerHeight);
    sidePos[3].x = x;
    sidePos[3].y = y + cornerHeight;
    sidePos[0].x += 0.5f * sideWidth;
    sidePos[0].y += 0.5f * cornerHeight;
    sidePos[1].x += 0.5f * cornerWidth;
    sidePos[1].y += 0.5f * sideHeight;
    sidePos[2].x += 0.5f * sideWidth;
    sidePos[2].y += 0.5f * cornerHeight;
    sidePos[3].x += 0.5f * cornerWidth;
    sidePos[3].y += 0.5f * sideHeight;
    sideSize[0].x = sideWidth + 2.0f * overlapX;
    sideSize[0].y = cornerHeight;
    sideSize[1].x = sideHeight + 2.0f * overlapY;
    sideSize[1].y = cornerWidth;
    sideSize[2].x = sideWidth + 2.0f * overlapX;
    sideSize[2].y = cornerHeight;
    sideSize[3].x = sideHeight + 2.0f * overlapY;
    sideSize[3].y = cornerWidth;
    for (int i = 0; i < 4; i++) {
        Font::VertexPosColorUV2* vertices = mCommands.NewArray<Font::VertexPosColorUV2>(4);
        if (vertices == 0) {
            return;
        }
        sideSize[i].x *= 0.5f;
        sideSize[i].y *= 0.5f;
        Matrix3x4 rotation = RotMatrix('z', 0.5f * (float)M_PI * i);
        Vector3 center(sidePos[i].x, sidePos[i].y, 0.0f);
        Vector3 positions[4];
        for (int j = 0; j < 4; j++) {
            positions[j].Set(j == 0 || j == 3 ? -sideSize[i].x : sideSize[i].x, j / 2 ? -sideSize[i].y : sideSize[i].y,
                             0.0f);
            positions[j] += Vector3(sidePos[i].x, sidePos[i].y, 0.0f);
            positions[j] = positions[j] - center;
            positions[j].Transform(rotation);
            positions[j] += center;
            positions[j] = mMatrix * positions[j];
            vertices[j].Set(positions[j], color,
                            Vector4(j == 0 || j == 3 ? 0.0f : 1.0f, j / 2 ? 0.0f : 1.0f,
                                    j == 0 || j == 3 ? 0.0f : 1.0f, j / 2 ? 0.0f : 1.0f));
        }
        command->mVertices[4 + i] = vertices;
    }
    int is2D = 1;
    if (mLayer == RenderManager::LAYER_3D_OBJECT || mLayer == RenderManager::LAYER_3D_ALPHA ||
        mLayer == RenderManager::LAYER_3D_DEBUG) {
        is2D = 0;
    }
    command->mIs2D = is2D;
    command->mCornerTexture = corner != 0 && corner->IsValid() ? corner->GetTexObj() : 0;
    command->mSideTexture = side != 0 && side->IsValid() ? side->GetTexObj() : 0;
    command->mZWrite = true;
    if (mLayer == RenderManager::LAYER_3D_ALPHA || mLayer == RenderManager::LAYER_3D_DEBUG) {
        command->mZWrite = false;
    }
    command->mBlendMode = blendMode;
    RenderManager::instance_->AddRender(command, mLayer, z);
}

void DrawHelper::DrawColliObject(ColliObject* object, int unused1, int color, int attrColor, int unused2, float depth) {
    ComDrawColliObject* command = mCommands.New<ComDrawColliObject>();
    if (command == 0) {
        return;
    }
    command->mIs2D = 0;
    command->mObject = object;
    command->mUnk08 = unused1;
    command->mColor = color;
    command->mAttrColor = attrColor;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawColliTree(ColliTree* tree, int unused1, int color, int attrColor, int unused2, float depth) {
    ComDrawColliTree* command = mCommands.New<ComDrawColliTree>();
    if (command == 0) {
        return;
    }
    command->mIs2D = 0;
    command->mTree = tree;
    command->mUnk08 = unused1;
    command->mColor = color;
    command->mAttrColor = attrColor;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawBox(const Vector3& center, const Vector3& halfSize, float depth, unsigned int color,
                         const Matrix3x4* matrix) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(20);
    if (vertices == 0) {
        return;
    }
    vertices[0].mPosition.Set(-halfSize.x, -halfSize.y, halfSize.z);
    vertices[1].mPosition.Set(-halfSize.x, halfSize.y, halfSize.z);
    vertices[2].mPosition.Set(halfSize.x, halfSize.y, halfSize.z);
    vertices[3].mPosition.Set(-halfSize.x, -halfSize.y, halfSize.z);
    vertices[4].mPosition.Set(halfSize.x, -halfSize.y, halfSize.z);
    vertices[5].mPosition.Set(halfSize.x, halfSize.y, halfSize.z);
    vertices[6].mPosition.Set(halfSize.x, halfSize.y, -halfSize.z);
    vertices[7].mPosition.Set(halfSize.x, -halfSize.y, halfSize.z);
    vertices[8].mPosition.Set(halfSize.x, -halfSize.y, -halfSize.z);
    vertices[9].mPosition.Set(halfSize.x, halfSize.y, -halfSize.z);
    vertices[10].mPosition.Set(-halfSize.x, halfSize.y, -halfSize.z);
    vertices[11].mPosition.Set(halfSize.x, -halfSize.y, -halfSize.z);
    vertices[12].mPosition.Set(-halfSize.x, -halfSize.y, -halfSize.z);
    vertices[13].mPosition.Set(-halfSize.x, halfSize.y, -halfSize.z);
    vertices[14].mPosition.Set(-halfSize.x, halfSize.y, halfSize.z);
    vertices[15].mPosition.Set(-halfSize.x, -halfSize.y, -halfSize.z);
    vertices[16].mPosition.Set(-halfSize.x, -halfSize.y, halfSize.z);
    vertices[17].mPosition.Set(halfSize.x, -halfSize.y, -halfSize.z);
    vertices[18].mPosition.Set(halfSize.x, halfSize.y, -halfSize.z);
    vertices[19].mPosition.Set(-halfSize.x, halfSize.y, halfSize.z);
    for (unsigned int i = 0; i < 20; i++) {
        if (matrix != 0) {
            vertices[i].mPosition.Transform(*matrix);
        }
        vertices[i].mPosition += center;
        vertices[i].mColor = color;
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = 19;
    command->mNumVertices = 20;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawCylinder(float x, float y, float z, float depth, float radius, float height, unsigned int num,
                              unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>((num + 1) * 2);
    if (vertices == 0) {
        return;
    }
    for (unsigned int i = 0; i < num + 1; i++) {
        Vector3 position(radius, 0.5f * height, 0.0f);
        position.Transform(RotMatrix('y', i * (2.0f * (float)M_PI / num)));
        position.x += x;
        position.y += y;
        position.z += z;
        vertices[i * 2].Set(position, color);
        position.y -= height;
        vertices[i * 2 + 1].Set(position, color);
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_TRIANGLESTRIP;
    command->mNumPrimitives = num * 2;
    command->mNumVertices = (num + 1) * 2;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawCylinderArrow(float x, float y, float z, float depth, float radius, float height, float rotationY,
                                   unsigned int num, unsigned int color) {
    DrawCylinder(x, y, z, depth, radius, height, num, color);
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(4);
    if (vertices == 0) {
        return;
    }
    Vector3 position(x, y + 0.5f * height, z);
    float half = 0.5f * radius;
    vertices[0].mPosition.Set(0.0f, 0.0f, radius);
    vertices[0].mColor = color;
    vertices[1].mPosition.Set(-half, 0.0f, 0.7f * -radius);
    vertices[1].mColor = color;
    vertices[2].mPosition.Set(0.0f, 0.0f, 0.0f);
    vertices[2].mColor = color;
    vertices[3].mPosition.Set(half, 0.0f, 0.7f * -radius);
    vertices[3].mColor = color;
    Matrix3x4 rotation = RotMatrix('y', rotationY);
    for (unsigned int i = 0; i < 4; i++) {
        vertices[i].mPosition.Transform(rotation);
        vertices[i].mPosition += position;
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_TRIANGLEFAN;
    command->mNumPrimitives = 2;
    command->mNumVertices = 4;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawCircle(float x, float y, float z, float depth, float radius, unsigned int num,
                            unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(num + 1);
    if (vertices == 0) {
        return;
    }
    for (unsigned int i = 0; i < num + 1; i++) {
        Vector3 position(radius, 0.0f, 0.0f);
        position.Transform(RotMatrix('y', i * (2.0f * (float)M_PI / num)));
        position.x += x;
        position.y += y;
        position.z += z;
        vertices[i].Set(position, color);
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = num;
    command->mNumVertices = num + 1;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawFan(float x, float y, float z, float rotationY, float depth, float radius, float angle,
                         unsigned int num, unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(num + 2);
    if (vertices == 0) {
        return;
    }
    Vector3 center(x, y, z);
    vertices[0].Set(center, color);
    Vector3 direction(0.0f, 0.0f, radius);
    direction.Transform(RotMatrix('y', rotationY - angle / 2.0f));
    for (unsigned int i = 1; i < num + 1; i++) {
        vertices[i].Set(direction + center, color);
        direction.Transform(RotMatrix('y', angle / (num - 1)));
    }
    vertices[num + 1].Set(center, color);
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = num + 1;
    command->mNumVertices = num + 2;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawLine(const Vector3& start, const Vector3& end, float depth, unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(2);
    if (vertices == 0) {
        return;
    }
    vertices[0].Set(start, color);
    vertices[1].Set(end, color);
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = 1;
    command->mNumVertices = 2;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawArrow(const Vector3& start, const Vector3& end, float depth, float headLength,
                           unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    LineVertex* vertices = mCommands.NewArray<LineVertex>(2);
    if (vertices == 0) {
        return;
    }
    vertices[0].Set(start, color);
    vertices[1].Set(end, color);
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = 1;
    command->mNumVertices = 2;
    command->mVertices = vertices;
    // BUG: mZWrite of this command is never set.
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);

    command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    vertices = mCommands.NewArray<LineVertex>(6);
    if (vertices == 0) {
        return;
    }
    Vector3 direction = end - start;
    float length = direction.GetLength();
    direction.Normalize();
    Vector3 up(0.0f, 1.0f, 0.0f);
    if (fabsf(direction.y) > 0.9f) {
        up.Set(1.0f, 0.0f, 0.0f);
    }
    Vector3 side = direction.Cross(up);
    if (headLength <= 0.0f) {
        headLength = 0.3f * length;
    }
    float radius = 0.3f * headLength;
    Vector3 base = Lerp(end, start, headLength / length);
    vertices[0].Set(end, color);
    for (int i = 0; i < 5; i++) {
        vertices[i + 1].mPosition = side * radius;
        vertices[i + 1].mPosition.Transform(RotMatrix(direction, 0.5f * (float)M_PI * i));
        vertices[i + 1].mColor = color;
        vertices[i + 1].mPosition += base;
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_TRIANGLEFAN;
    command->mNumPrimitives = 4;
    command->mNumVertices = 6;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawLineSphere(const Vector3& center, float radius, float depth, unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    // Four circles through the poles, a quarter down to the x axis and four circles through that axis.
    unsigned int num = 8;
    unsigned int numVertices = num * 4 + num / 4 + num * 4 + 1;
    LineVertex* vertices = mCommands.NewArray<LineVertex>(numVertices);
    if (vertices == 0) {
        return;
    }
    vertices[0].Set(Vector3(center.x, center.y + radius, center.z), color);
    for (unsigned int i = 0; i < 4; i++) {
        Matrix3x4 rotation = RotMatrix('y', 0.25f * (float)M_PI * i);
        for (unsigned int j = 0; j < num; j++) {
            Vector3 position(0.0f, radius, 0.0f);
            position.Transform(RotMatrix('z', (j + 1) * (2.0f * (float)M_PI / num)));
            position.Transform(rotation);
            position += center;
            vertices[i * num + j + 1].Set(position, color);
        }
    }
    for (unsigned int i = 0; i < num / 4; i++) {
        Vector3 position(0.0f, radius, 0.0f);
        position.Transform(RotMatrix('z', (i + 1) * (2.0f * (float)M_PI / num)));
        position += center;
        vertices[num * 4 + i + 1].Set(position, color);
    }
    for (unsigned int i = 0; i < 4; i++) {
        Matrix3x4 rotation = RotMatrix('x', 0.25f * (float)M_PI * i);
        for (unsigned int j = 0; j < num; j++) {
            Vector3 position(-radius, 0.0f, 0.0f);
            position.Transform(RotMatrix('y', (j + 1) * (2.0f * (float)M_PI / num)));
            position.Transform(rotation);
            position += center;
            vertices[(i + 4) * num + num / 4 + j + 1].Set(position, color);
        }
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_LINESTRIP;
    command->mNumPrimitives = numVertices - 1;
    command->mNumVertices = numVertices;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawCone(const Vector3& position, const Vector3& direction, float length, float angle, float depth,
                          unsigned int color) {
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    int num = 12;
    int numVertices = num * 4;
    LineVertex* vertices = mCommands.NewArray<LineVertex>(numVertices);
    if (vertices == 0) {
        return;
    }
    Vector3 up(0.0f, 1.0f, 0.0f);
    if (fabsf(direction.Dot(up)) > 0.99f) {
        up = Vector3(0.0f, 0.0f, -1.0f);
    }
    Vector3 side = direction.Cross(up).GetNormalize();
    up = side.Cross(direction).GetNormalize();
    Camera camera;
    camera.SetPosition(Vector3(0.0f, 0.0f, 0.0f));
    camera.SetTarget(-direction);
    camera.SetUpVector(up);
    camera.CalcMatrix();
    Matrix3x4 view(camera.mViewMtx);
    Matrix3x4 translation = TransMatrix(position);
    Matrix3x4 matrix = translation * view;
    float radius = length * sinf(math::DegreeToRadian(angle));
    float current = 0.0f;
    float step = 2.0f * (float)M_PI / num;
    for (int i = 0; i < num; i++) {
        Vector3 scale(radius, radius, 1.0f);
        Vector3 from(cosf(current), -sinf(current), length);
        Vector3 to(cosf(current + step), -sinf(current + step), length);
        from *= scale;
        to *= scale;
        Vector3 start = matrix * from;
        Vector3 end = matrix * to;
        vertices[i * 4].Set(start, color);
        vertices[i * 4 + 1].Set(end, color);
        vertices[i * 4 + 2].Set(position, color);
        vertices[i * 4 + 3].Set(start, color);
        current += step;
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_LINES;
    command->mNumPrimitives = numVertices / 2;
    command->mNumVertices = numVertices;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawCapsule(const Vector3& start, const Vector3& end, float radius, float depth, unsigned int color) {
    DrawLineSphere(start, radius, depth, color);
    if (start == end) {
        return;
    }
    DrawLineSphere(end, radius, depth, color);
    ComDrawLine* command = mCommands.New<ComDrawLine>();
    if (command == 0) {
        return;
    }
    int numVertices = 16;
    LineVertex* vertices = mCommands.NewArray<LineVertex>(numVertices);
    if (vertices == 0) {
        return;
    }
    Vector3 direction = end - start;
    if (direction.GetSquareLength() < 1e-5f) {
        return;
    }
    direction.Normalize();
    Vector3 side;
    if (fabsf(direction.y) > 0.99f) {
        side.Set(0.0f, 0.0f, radius);
    } else {
        side = direction.Cross(Vector3(0.0f, 1.0f, 0.0f));
        side.Normalize();
        side *= radius;
    }
    Vector3 position;
    for (unsigned int i = 0; i < 8; i++) {
        position = side;
        position.Transform(RotMatrix(direction, 0.25f * (float)M_PI * i));
        vertices[i * 2].Set(position + start, color);
        vertices[i * 2 + 1].Set(position + end, color);
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_LINES;
    command->mNumPrimitives = 8;
    command->mNumVertices = numVertices;
    command->mVertices = vertices;
    command->mZWrite = true;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawD3RectMask(const Vector3& position, const Vector3& rotation, const Vector3& scale, float depth,
                                const Vector2& uvMin, const Vector2& uvMax, unsigned int color, Texture* texture,
                                Texture* mask, int zTest) {
    ComDrawD3TextureMask* command = mCommands.New<ComDrawD3TextureMask>();
    if (command == 0) {
        return;
    }
    Vertex* vertices = mCommands.NewArray<Vertex>(4);
    if (vertices == 0) {
        return;
    }
    Matrix3x4 matrix = TransMatrix(position);
    matrix.Rotate(rotation);
    matrix.Scale(scale);
    Vector3 positions[4];
    for (int i = 0; i < 4; i++) {
        positions[i].Set(i % 2 ? -0.5f : 0.5f, i / 2 ? 0.5f : -0.5f, 0.0f);
        positions[i].Transform(matrix);
        vertices[i].Set(positions[i], color, Vector2(i % 2 ? uvMin.x : uvMax.x, i / 2 ? uvMin.y : uvMax.y));
    }
    command->mIs2D = 0;
    command->mPrimitive = GX_TRIANGLESTRIP;
    command->mNumPrimitives = 2;
    command->mNumVertices = 4;
    command->mTexture = texture;
    command->mMask = mask;
    command->mVertices = vertices;
    command->mZTest = zTest;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::DrawD3Vertices(const Vertex* vertices, int num, GXPrimitive primitive, Texture* texture, Texture* mask,
                                float depth) {
    ComDrawD3TextureMask* command = mCommands.New<ComDrawD3TextureMask>();
    if (command == 0) {
        return;
    }
    Vertex* copy = mCommands.NewArray<Vertex>(num);
    if (copy == 0) {
        return;
    }
    memcpy(copy, vertices, sizeof(Vertex) * num);
    command->mIs2D = 0;
    command->mPrimitive = primitive;
    command->mNumPrimitives = GraphicsDevice::GetPrimitiveNum(num, primitive);
    command->mNumVertices = num;
    command->mTexture = texture;
    command->mMask = mask;
    command->mVertices = copy;
    command->mZTest = 1;
    RenderManager::instance_->AddRender(command, RenderManager::LAYER_3D_DEBUG, depth);
}

void DrawHelper::ComDrawLine::Render(RenderManager* render) {
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GraphicsDevice::instance_->ApplyRenderStates();
        GXBegin(mPrimitive, GX_VTXFMT0, mNumVertices);
        for (int i = 0; i < mNumVertices; i++) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
            unsigned int color = mVertices[i].mColor;
            GXColor1u32(color << 8 | color >> 24);
        }
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GraphicsDevice::instance_->ApplyRenderStates();
        GXBegin(mPrimitive, GX_VTXFMT0, mNumVertices);
        for (int i = 0; i < mNumVertices; i++) {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
            unsigned int color = mVertices[i].mColor;
            GXColor1u32(color << 8 | color >> 24);
        }
    }
}

void DrawHelper::ComDrawTexture::Render(RenderManager* render) {
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    GraphicsDevice::instance_->LoadTexObj(mTexture, 0);
    GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        if (mIs2D == 1) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
        } else {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        }
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUV.x, mVertices[i].mUV.y);
    }
}

void DrawHelper::ComDrawTextureAdd::Render(RenderManager* render) {
    GraphicsDevice::instance_->ApplyRenderStates();
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    GraphicsDevice::instance_->LoadTexObj(mTexture, 0);
    switch (mBlendMode) {
        case BLEND_ALPHA:
            GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_ADD:
            GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SCREEN:
            GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_INVSRCCLR, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT:
            GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_ZERO, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT2:
            GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_ZERO, GX_BL_INVSRCCLR, GX_LO_CLEAR);
            break;
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        if (mIs2D == 1) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
        } else {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        }
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUV.x, mVertices[i].mUV.y);
    }
    GXSetBlendMode(mBlend != 0 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

void DrawHelper::ComDrawTextureMask::Render(RenderManager* render) {
    GraphicsDevice::instance_->ApplyRenderStates();
    GXSetNumChans(1);
    GXSetNumTexGens(2);
    GXSetNumTevStages(2);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    GraphicsDevice::instance_->LoadTexObj(mTexture != 0 ? mTexture : DrawHelper::instance_->mWhite.GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(mMask != 0 ? mMask : DrawHelper::instance_->mWhite.GetTexObj(), 1);
    switch (mBlendMode) {
        case BLEND_ALPHA:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_ADD:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SCREEN:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_INVSRCCLR, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT2:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVSRCCLR, GX_LO_CLEAR);
            break;
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX1, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    }
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        if (mIs2D == 1) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
        } else {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        }
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUv.x, mVertices[i].mUv.y);
        GXTexCoord2f32(mVertices[i].mUv.z, mVertices[i].mUv.w);
    }
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

void DrawHelper::ComDrawTextureMono::Render(RenderManager* render) {
    // Every texture stage adds one row of the matrix.
    Matrix4x4 matrix;
    SetLuminanceMatrix(matrix, 1.0f);
    Color colors[4];
    for (int i = 0; i < 3; i++) {
        colors[i] = Color((GXColor)Color(matrix.m[i][0], matrix.m[i][1], matrix.m[i][2], matrix.m[i][3]));
    }
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(4);
    GraphicsDevice::instance_->LoadTexObj(mTexture, 0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetTevKColor(GX_KCOLOR0, colors[0]);
    GXSetTevKColor(GX_KCOLOR1, colors[1]);
    GXSetTevKColor(GX_KCOLOR2, colors[2]);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP1, GX_TEV_SWAP1);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP2, GX_TEV_SWAP2);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K2);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP3, GX_TEV_SWAP3);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevDirect(GX_TEVSTAGE3);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        if (mIs2D == 1) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
        } else {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        }
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUV.x, mVertices[i].mUV.y);
    }
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

void DrawHelper::ComDrawTextureMaskMono::Render(RenderManager* render) {
    GraphicsDevice::instance_->ApplyRenderStates();
    // Every texture stage adds one row of the matrix.
    Matrix4x4 matrix;
    SetLuminanceMatrix(matrix, 1.0f);
    Color colors[4];
    for (int i = 0; i < 3; i++) {
        colors[i] = Color((GXColor)Color(matrix.m[i][0], matrix.m[i][1], matrix.m[i][2], matrix.m[i][3]));
    }
    GXSetNumChans(1);
    GXSetNumTexGens(2);
    GXSetNumTevStages(4);
    GXSetTevKColor(GX_KCOLOR0, colors[0]);
    GXSetTevKColor(GX_KCOLOR1, colors[1]);
    GXSetTevKColor(GX_KCOLOR2, colors[2]);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP1, GX_TEV_SWAP1);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP2, GX_TEV_SWAP2);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K2);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP3, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevDirect(GX_TEVSTAGE3);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    GraphicsDevice::instance_->LoadTexObj(mTexture != 0 ? mTexture : DrawHelper::instance_->mWhite.GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(mMask != 0 ? mMask : DrawHelper::instance_->mWhite.GetTexObj(), 1);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX1, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    }
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        if (mIs2D == 1) {
            GXPosition2f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y);
        } else {
            GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        }
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUv.x, mVertices[i].mUv.y);
        GXTexCoord2f32(mVertices[i].mUv.z, mVertices[i].mUv.w);
    }
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

void DrawHelper::ComDrawFont::Render(RenderManager* render) {
    GraphicsDevice* device = GraphicsDevice::instance_;
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ONE, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    if (mAdd) {
        device->SetBlendMode(GraphicsDevice::BLEND_ADD);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    } else {
        device->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
    Font::instance_->mMatrix = mMatrix;
    if (mShadowKind == SHADOW_DROP) {
        mFlags |= Font::DRAW_SHADOW;
    } else if (mShadowKind == SHADOW_OUTLINE4) {
        mFlags |= Font::DRAW_OUTLINE4;
    } else if (mShadowKind == SHADOW_OUTLINE8) {
        mFlags |= Font::DRAW_OUTLINE8;
    }
    Font::instance_->DrawText(render, mX, mY, mWidth, mHeight, mText, mColor, mFlags, mLang, mSpacing, mShadowColor,
                              mShadowOffset.x, mShadowOffset.y);
    Font::instance_->mMatrix.SetIdentity();
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    if (mAdd) {
        device->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
}

void DrawHelper::ComDrawFontSideFade::Render(RenderManager* render) {
    int length = wcslen(mText);
    float x = mX - mLeft;
    float fade = mAreaWidth * mFade;
    float right = mAreaWidth - fade - mWidth;
    static_vector<Font::FontParts, 512>& parts = Font::instance_->mParts;
    int num = 0;
    parts.resize(length);
    for (int i = 0; i < length; i++) {
        wchar_t code = mText[i];
        if (0.0f <= x && x <= mAreaWidth - mWidth) {
            Font::FontParts& part = parts[num];
            if (x < fade) {
                part.mAlpha = (unsigned int)(255.0f * (x / fade)) << 24;
            } else if (right < x) {
                part.mAlpha = (unsigned int)(255.0f * (1.0f - (x - right) / fade)) << 24;
            } else {
                part.mAlpha = 0xFF000000;
            }
            part.mX = x + mLeft;
            part.mText[0] = code;
            part.mText[1] = 0;
            num++;
        }
        x += Font::instance_->GetFontSizeUnicode(mWidth, code, mFlags & 1, mLang);
    }

    GraphicsDevice* device = GraphicsDevice::instance_;
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ONE, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    if (mAdd) {
        device->SetBlendMode(GraphicsDevice::BLEND_ADD);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    } else {
        device->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
    Font::instance_->mMatrix = mMatrix;
    if (mShadowKind == SHADOW_DROP) {
        mFlags |= Font::DRAW_SHADOW;
    } else if (mShadowKind == SHADOW_OUTLINE4) {
        mFlags |= Font::DRAW_OUTLINE4;
    } else if (mShadowKind == SHADOW_OUTLINE8) {
        mFlags |= Font::DRAW_OUTLINE8;
    }
    for (int i = 0; i < num; i++) {
        const Font::FontParts& part = parts[i];
        Font::instance_->DrawText(render, part.mX, mY, mWidth, mHeight, part.mText,
                                  (mColor & 0xFFFFFF) | part.mAlpha, mFlags, mLang, mSpacing,
                                  (mShadowColor & 0xFFFFFF) | part.mAlpha, mShadowOffset.x, mShadowOffset.y);
    }
    Font::instance_->mMatrix.SetIdentity();
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    if (mAdd) {
        device->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
}

void DrawHelper::ComDrawColliObject::Render(RenderManager* render) {
    GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 2);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetChanAmbColor(GX_COLOR0, MakeGXColor(0, 0, 0, 0));
    GXSetChanMatColor(GX_COLOR0, MakeGXColor(0, 0xFF, 0, 0xFF));
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    mObject->DrawEdges(mColor, mAttrColor, -1);
}

void DrawHelper::ComDrawColliTree::Render(RenderManager* render) {
    GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 2);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetChanAmbColor(GX_COLOR0, MakeGXColor(0, 0, 0, 0));
    GXSetChanMatColor(GX_COLOR0, MakeGXColor(0, 0xFF, 0, 0xFF));
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    mTree->DrawEdges(mColor, mAttrColor, -1);
}

void DrawHelper::ComDrawD3TextureMask::Render(RenderManager* render) {
    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
    device->SetRenderState(STATE_TYPE_CULL_BACK, 0);
    device->SetZMode(mZTest, 2, false);
    GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    if (mMask == 0) {
        mMask = &DrawHelper::instance_->mWhite;
    }
    if (mTexture != 0) {
        GXSetNumTevStages(2);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR_NULL);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        GraphicsDevice::instance_->LoadTexObj(mTexture->GetTexObj(), 0);
        GraphicsDevice::instance_->LoadTexObj(mMask->GetTexObj(), 1);
    } else {
        GXSetNumTevStages(1);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ONE, GX_CC_RASC, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        GraphicsDevice::instance_->LoadTexObj(mMask->GetTexObj(), 0);
    }
    GraphicsDevice::instance_->SetMaterialStages(0, 0, 0, 0, 0);
    GraphicsDevice::instance_->SetVertexDescriptor(0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(mPrimitive, GX_VTXFMT0, mNumVertices);
    for (int i = 0; i < mNumVertices; i++) {
        GXPosition3f32(mVertices[i].mPosition.x, mVertices[i].mPosition.y, mVertices[i].mPosition.z);
        unsigned int color = mVertices[i].mColor;
        GXColor1u32(color << 8 | color >> 24);
        GXTexCoord2f32(mVertices[i].mUV.x, mVertices[i].mUV.y);
    }
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

void DrawHelper::ComDrawWindow::Render(RenderManager* render) {
    GraphicsDevice::instance_->ApplyRenderStates();
    GXSetNumChans(1);
    GXSetNumTexGens(2);
    GXSetNumTevStages(2);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    if (mIs2D == 1) {
        Matrix3x4 identity;
        identity.SetIdentity();
        GXLoadPosMtxImm(identity.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    } else {
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetZMode(1, 2, mZWrite);
        GXLoadPosMtxImm(render->GetCamera().mViewMtx.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
    }
    switch (mBlendMode) {
        case BLEND_ALPHA:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_ADD:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SCREEN:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_INVSRCCLR, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case BLEND_SUBTRACT2:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVSRCCLR, GX_LO_CLEAR);
            break;
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX1, GX_DIRECT);
    if (mIs2D == 1) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    }
    for (unsigned int i = 0; i < 8; i++) {
        GraphicsDevice::instance_->LoadTexObj(DrawHelper::instance_->mWhite.GetTexObj(), 0);
        if (i < 4) {
            GraphicsDevice::instance_->LoadTexObj(
                mCornerTexture != 0 ? mCornerTexture : DrawHelper::instance_->mWhite.GetTexObj(), 1);
        } else {
            GraphicsDevice::instance_->LoadTexObj(
                mSideTexture != 0 ? mSideTexture : DrawHelper::instance_->mWhite.GetTexObj(), 1);
        }
        GraphicsDevice::instance_->ApplyRenderStates();
        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        for (int j = 0; j < 4; j++) {
            if (mIs2D == 1) {
                GXPosition2f32(mVertices[i][j].mPosition.x, mVertices[i][j].mPosition.y);
            } else {
                GXPosition3f32(mVertices[i][j].mPosition.x, mVertices[i][j].mPosition.y, mVertices[i][j].mPosition.z);
            }
            unsigned int color = mVertices[i][j].mColor;
            GXColor1u32(color << 8 | color >> 24);
            GXTexCoord2f32(mVertices[i][j].mUv.x, mVertices[i][j].mUv.y);
            GXTexCoord2f32(mVertices[i][j].mUv.z, mVertices[i][j].mUv.w);
        }
    }
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

}  // namespace atn
