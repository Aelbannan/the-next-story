#include "atn/D2A_Window.h"

#include "atn/D2A_Data.h"
#include "atn/D2A_Manager.h"
#include "atn/DrawHelper.h"

namespace atn {

D2A_Window::D2A_Window(D2A_Data* data, int index)
    : D2A_Common(data, index) {
    mType = PART_WINDOW;
    mResource = 0;
    mScale = Vector2(1.0f, 1.0f);
    mBorder = Vector2(0.0f, 0.0f);
}

D2A_Window::~D2A_Window() {
}

void D2A_Window::Draw() {
    if (!CheckRange()) {
        return;
    }

    D2ARect rect;
    Color color;
    D2AParam param;
    D2AOutTransform outTransform;

    CalcPlacement(&rect, &color, &param, &outTransform);

    Color shadowColor(outTransform.mColor);

    if (mData->GetWindowCallback() != 0) {
        if (mShadowKind == DrawHelper::SHADOW_NONE) {
            mData->GetWindowCallback()(this, &color, 0);
        } else {
            mData->GetWindowCallback()(this, &color, &shadowColor);
        }
    }

    if (color.a <= 0.0f) {
        return;
    }

    shadowColor.a = shadowColor.a * color.a;

    DrawFrame(mResource, color.ToArgbSecond(), rect.mX, rect.mY,
              rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);

    if (mShadowKind == DrawHelper::SHADOW_DROP) {
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX + outTransform.mShadowOffsetX, rect.mY + outTransform.mShadowOffsetY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
    } else if (mShadowKind == DrawHelper::SHADOW_OUTLINE4) {
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX + outTransform.mShadowOffsetX, rect.mY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(), rect.mX,
                  rect.mY + outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth,
                  rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX - outTransform.mShadowOffsetX, rect.mY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(), rect.mX,
                  rect.mY - outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth,
                  rect.mHeight, param.mBlend);
    } else if (mShadowKind == DrawHelper::SHADOW_OUTLINE8) {
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX + outTransform.mShadowOffsetX, rect.mY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(), rect.mX,
                  rect.mY + outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth,
                  rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX - outTransform.mShadowOffsetX, rect.mY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(), rect.mX,
                  rect.mY - outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth,
                  rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX + outTransform.mShadowOffsetX, rect.mY + outTransform.mShadowOffsetY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX + outTransform.mShadowOffsetX, rect.mY - outTransform.mShadowOffsetY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX - outTransform.mShadowOffsetX, rect.mY - outTransform.mShadowOffsetY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
        DrawFrame(mResource, shadowColor.ToArgb(),
                  rect.mX - outTransform.mShadowOffsetX, rect.mY + outTransform.mShadowOffsetY,
                  0.001f + rect.mZ, rect.mWidth, rect.mHeight, param.mBlend);
    }
}

void D2A_Window::DrawFrame(int resource, unsigned int color, float x, float y, float z, float w, float h,
                           int blendMode) {
    Texture* corner = D2A_Manager::instance_->GetWindowTexture(resource, 0);
    Texture* side = D2A_Manager::instance_->GetWindowTexture(resource, 1);
    DrawHelper* helper = DrawHelper::instance_;
    if (corner != 0 && side != 0) {
        helper->DrawWindow(x, y, z, w, h, mBorder.x, mBorder.y, mScale.x, mScale.y, color, corner, side, blendMode);
    }
}

} // namespace atn
