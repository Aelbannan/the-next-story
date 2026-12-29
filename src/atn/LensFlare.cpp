#include "atn/LensFlare.h"

#include "atn/AABB.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/Light.h"
#include "atn/MathUtil.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/Sphere.h"

#include <revolution/GX.h>
#include <stdio.h>

namespace atn {

LensFlare::LensFlare(int type, int count, const Vector3& position, float radius)
    : mType(type), mPosition(position), mRadius(radius) {
    for (int i = 0; i < 6; i++) {
        char name[256];
        sprintf(name, "common/fx_lensflare%02d.texture", i + 1);
        mTextures[i].LoadRequest(name);
    }
    mFlares.Create(count, MEMORY_TAG_6);

    MindowsFolder* folder = mMindows.CreateFolder(RenderConfig::instance_->mFolder, "LensFlare");
    for (unsigned int i = 0; i < mFlares.size(); i++) {
        Element& flare = mFlares[i];
        flare.mPosition = 0.0f;
        flare.mSize = 0.0f;
        flare.mType = 0;
        flare.mColor = Color(1.0f, 1.0f, 1.0f, 1.0f);

        char name[256];
        sprintf(name, "Flare %d", i);
        MindowsFolder* sub = folder->AddFolder(name);
        sub->AddInt("Type", &flare.mType, 0, 6, 1, 0, 0);
        sub->AddFloat("Size", &flare.mSize, 0.0f, 1000.0f, 0.1f, 0, 0);
        sub->AddFloat("Position", &flare.mPosition, -100.0f, 100.0f, 0.01f, 0, 0);
        sub->AddColorRGBA("Color", &flare.mColor, 0.0f, 1.0f, 0.01f, 0, 0);
    }
}

LensFlare::~LensFlare() {}

int LensFlare::IsLoading() {
    int result = 0;
    for (int i = 0; i < 6; i++) {
        result |= mTextures[i].IsLoading();
    }
    return result;
}

void LensFlare::Draw() {
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_2D_EFFECT, 0.0f);
}

void LensFlare::Render(RenderManager* render) {
    render->SetScene(0);
    if (mType == 1) {
        Light* light = render->GetScene()->GetLight(0);
        Vector3 dir = -light->GetDirection();
        mPosition = render->GetCamera().GetPosition() + dir * 800.0f;
    }

    Sphere sphere;
    sphere.mCenter = mPosition;
    sphere.mRadius = mRadius;
    if (render->GetCamera().GetFrustum().IsInside(sphere) == 0) {
        return;
    }

    AABB box;
    box.mMin = sphere.mCenter - Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
    box.mMax = sphere.mCenter + Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
    float occluded = RenderManager::instance_->GetHiddenRate(box);
    if (1.0f == occluded) {
        return;
    }

    AABB screen = box.ProjectWorldToScreen();
    float origArea = (screen.mMin.x - screen.mMax.x) * (screen.mMin.y - screen.mMax.y);
    float width = GraphicsDevice::instance_->GetWidth();
    float height = GraphicsDevice::instance_->GetHeight();
    screen.mMin.x = Clamp(screen.mMin.x, 0.0f, width);
    screen.mMin.y = Clamp(screen.mMin.y, 0.0f, height);
    screen.mMax.x = Clamp(screen.mMax.x, 0.0f, width);
    screen.mMax.y = Clamp(screen.mMax.y, 0.0f, height);
    float clipped = (screen.mMin.x - screen.mMax.x) * (screen.mMin.y - screen.mMax.y) / origArea;
    DrawFlares(Clamp((1.0f - occluded) - (1.0f - clipped), 0.0f, 1.0f));
}

// Half the size of the quad around the light in LensFlare::DrawFlares. Set from an integer, as in chr/ControlCdn.cpp:
// the compiler then keeps it as a variable at this place, as the game does (0x80880AF0). The name is descriptive.
static const float LIGHT_QUAD_SIZE = 50;

void LensFlare::DrawFlare(const Vector3& center, const Vector3& axisV, const Vector3& axisU, const Color& color) {
    DrawHelper::Vertex vertices[10];
    vertices[0].Set(center, color.ToArgb(), Vector2(0.0f, 1.0f));
    vertices[1].Set(center + axisV, color.ToArgb(), Vector2(0.0f, 0.0f));
    vertices[2].Set(center + axisV + axisU, color.ToArgb(), Vector2(1.0f, 0.0f));
    vertices[3].Set(center + axisU, color.ToArgb(), Vector2(1.0f, 1.0f));
    vertices[4].Set(center - axisV + axisU, color.ToArgb(), Vector2(1.0f, 0.0f));
    vertices[5].Set(center - axisV, color.ToArgb(), Vector2(0.0f, 0.0f));
    vertices[6].Set(center - axisV - axisU, color.ToArgb(), Vector2(1.0f, 0.0f));
    vertices[7].Set(center - axisU, color.ToArgb(), Vector2(1.0f, 1.0f));
    vertices[8].Set(center + axisV - axisU, color.ToArgb(), Vector2(1.0f, 0.0f));
    vertices[9].Set(center + axisV, color.ToArgb(), Vector2(0.0f, 0.0f));

    GXBegin(GX_TRIANGLEFAN, GX_VTXFMT0, 10);
    for (int i = 0; i < 10; i++) {
        GXPosition3f32(vertices[i].mPosition.x, vertices[i].mPosition.y, vertices[i].mPosition.z);
        GXColor1u32(vertices[i].mColor << 8 | vertices[i].mColor >> 24);
        GXTexCoord2f32(vertices[i].mUV.x, vertices[i].mUV.y);
    }
}

void LensFlare::DrawFlares(float rate) {
    RenderManager* render = RenderManager::instance_;
    Light* light = render->GetScene()->GetLight(0);
    Vector3 lightDir = -light->GetDirection();
    Vector3 lightPos = render->mCamera.GetPosition() + lightDir * 800.0f;
    Vector3 right = render->mCamera.GetViewMtx().GetRow0();
    Vector3 up = render->mCamera.GetViewMtx().GetRow1();

    // The game sets these four corners up and does not draw them.
    float size = LIGHT_QUAD_SIZE;
    DrawHelper::Vertex vertices[4];
    unsigned int color = 0xFFFFFFFF;
    vertices[0].Set(lightPos + up * size - right * size, color, Vector2(0.0f, 0.0f));
    vertices[1].Set(lightPos + up * size + right * size, color, Vector2(1.0f, 0.0f));
    vertices[2].Set(lightPos - up * size - right * size, color, Vector2(0.0f, 1.0f));
    vertices[3].Set(lightPos - up * size + right * size, color, Vector2(1.0f, 1.0f));

    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

    GraphicsDevice::instance_->SetZMode(0, 7, false);
    GraphicsDevice::instance_->SetBlendMode(GraphicsDevice::BLEND_ADD);

    Matrix3x4 mtx;
    mtx.SetIdentity();
    GXLoadPosMtxImm(mtx.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    Vector3 screenPos = render->GetScreenPosition(lightPos);
    screenPos.z = 0.0f;
    float width = GraphicsDevice::instance_->GetWidth();
    float height = GraphicsDevice::instance_->GetHeight();
    Vector3 center(0.5f * width, 0.5f * height, 1.0f);
    Vector3 dir(screenPos.x - center.x, screenPos.y - center.y, 0.0f);
    up = Vector3(0.0f, 1.0f, 0.0f);
    right = Vector3(1.0f, 0.0f, 0.0f);

    GraphicsDevice::instance_->ApplyRenderStates();

    for (unsigned int i = 0; i < mFlares.size(); i++) {
        Element& flare = mFlares[i];
        if (flare.mType != 0) {
            GraphicsDevice::instance_->SetTexture(0, &mTextures[flare.mType - 1]);
            Vector3 v = up * flare.mSize;
            v.y *= height / width;
            Vector3 u = right * flare.mSize;
            DrawFlare(Vector3(0.5f * width, 0.5f * height, 0.0f) + dir * flare.mPosition, v, u,
                      Color(flare.mColor.r, flare.mColor.g, flare.mColor.b, rate));
        }
    }
}

int LensFlare::IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
    return 1;
}

void LensFlare::Prerender(RenderManager* render) {}

}  // namespace atn
