#include "atn/Layer2DBlur.h"

#include "atn/GraphicsDevice.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

#include <math.h>
#include <revolution/GX.h>

namespace atn {

Layer2DBlur::Layer2DBlur() : Layer2D("Blur2D") {}

void Layer2DBlur::Begin() {
    Layer2D::Begin();
}

void Layer2DBlur::End() {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    GXPixModeSync();
    RenderManager::instance_->CopyFrameBuffer(1);
    width /= 4;
    height /= 4;

    unsigned char* buffer0 = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, GX_TF_RGBA8);
    GXTexObj texture0;
    GXInitTexObj(&texture0, buffer0, width, height, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture0, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    unsigned char* buffer1 = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, GX_TF_RGBA8);
    GXTexObj texture1;
    GXInitTexObj(&texture1, buffer1, width, height, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture1, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevDirect(GX_TEVSTAGE0);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GraphicsDevice::instance_->SetViewport(0, 0, width << 1, height << 1);
    RenderManager::instance_->DrawFullScreen();
    GXSetTexCopySrc(0, 0, (u16)width * 2, (u16)height * 2);
    GXSetTexCopyDst(width, height, GX_TF_RGBA8, GX_TRUE);
    GXCopyTex(buffer0, GX_TRUE);
    GXPixModeSync();

    BlurTexture(&texture0, buffer1, width, height, GX_TF_RGBA8,
                cosf(RenderConfig::instance_->m2DBlurAngle) * RenderConfig::instance_->Get2DBlurWidth(),
                -sinf(RenderConfig::instance_->m2DBlurAngle) * RenderConfig::instance_->Get2DBlurWidth());
    BlurTexture(&texture1, buffer0, width, height, GX_TF_RGBA8,
                -sinf(RenderConfig::instance_->m2DBlurAngle) * RenderConfig::instance_->Get2DBlurHeight(),
                cosf(RenderConfig::instance_->m2DBlurAngle) * RenderConfig::instance_->Get2DBlurHeight());

    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GraphicsDevice::instance_->LoadTexObj(&texture0, 0);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->ResetViewport();
    RenderManager::instance_->DrawFullScreen();
    Layer2D::End();
}

}  // namespace atn
