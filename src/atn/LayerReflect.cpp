#include "atn/LayerReflect.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/RenderConfig.h"

#include <revolution/GX.h>

namespace atn {

LayerReflect::LayerReflect() : Layer3D("Reflect", 3, -0x1B, 1) {
    mTexture.Create(GraphicsDevice::instance_->GetWidth() / 2, GraphicsDevice::instance_->GetHeight() / 2, GX_TF_RGB565,
                    0, "ReflectionTexture");
    GXInitTexObjLOD(mTexture.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

void LayerReflect::Begin() {
    GraphicsDevice* device = GraphicsDevice::instance_;
    Layer3D::Begin();
    int height = GXGetTexObjHeight(mTexture.GetTexObj());
    int width = GXGetTexObjWidth(mTexture.GetTexObj());
    device->SetViewport(0, 0, width, height);
}

void LayerReflect::End() {
    GraphicsDevice* device = GraphicsDevice::instance_;
    int width = GXGetTexObjWidth(mTexture.GetTexObj());
    int height = GXGetTexObjHeight(mTexture.GetTexObj());
    unsigned char* buffer = mTexture.mBuffer;
    GXSetCopyClear(ArgbToGXColor(device->mClearColor), 0xFFFFFF);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, GX_TF_RGB565, GX_FALSE);
    GXCopyTex(buffer, GX_TRUE);
    GXPixModeSync();
    Layer3D::End();
    GraphicsDevice::instance_->ResetViewport();
    if (RenderConfig::instance_->mViewReflection != 0) {
        DrawHelper::instance_->DrawD2(
            32.0f, (float)(GraphicsDevice::instance_->GetHeight() - GraphicsDevice::instance_->GetHeight() / 4) - 16.0f,
            0.0f, GraphicsDevice::instance_->GetWidth() / 4.0f, GraphicsDevice::instance_->GetHeight() / 4.0f,
            0xFFFFFFFF, &mTexture, false);
    }
}

LayerReflect::~LayerReflect() {}

}  // namespace atn
