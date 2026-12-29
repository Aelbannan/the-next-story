#include "atn/D2A_Frame.h"

#include "atn/DrawHelper.h"

namespace atn {

D2A_Frame::D2A_Frame(D2A_Data* data, int index) : D2A_Common(data, index) {
    mType = PART_FRAME;
}

D2A_Frame::~D2A_Frame() {
}

void D2A_Frame::Draw() {
    if (!CheckRange()) {
        return;
    }

    D2ARect rect;
    D2AOutTransform outTransform;
    Color color;
    D2AParam param;

    CalcPlacement(&rect, &color, &param, &outTransform);

    if (color.a <= 0.0f) {
        return;
    }
    Color shadowColor = outTransform.mColor;
    shadowColor.a = shadowColor.a * color.a;
    unsigned int packedColor = color.ToArgb();
    unsigned int packedShadowColor = shadowColor.ToArgb();
    Texture* white = DrawHelper::instance_->GetWhiteTexture();

    DrawHelper::instance_->DrawD2UV(rect.mX, rect.mY, rect.mZ, rect.mWidth, rect.mHeight,
        0.0f, 0.0f, 1.0f, 1.0f, packedColor, white, param.mBlend, 1);

    if (mShadowKind == DrawHelper::SHADOW_DROP) {
        DrawHelper::instance_->DrawD2UV(rect.mX + outTransform.mShadowOffsetX, rect.mY +
            outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f,
            1.0f, packedShadowColor, white, param.mBlend, 1);
    } else if (mShadowKind == DrawHelper::SHADOW_OUTLINE4) {
        DrawHelper::instance_->DrawD2UV(rect.mX + outTransform.mShadowOffsetX, rect.mY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX, rect.mY + outTransform.mShadowOffsetY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX - outTransform.mShadowOffsetX, rect.mY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX, rect.mY - outTransform.mShadowOffsetY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
    } else if (mShadowKind == DrawHelper::SHADOW_OUTLINE8) {
        DrawHelper::instance_->DrawD2UV(rect.mX + outTransform.mShadowOffsetX, rect.mY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX, rect.mY + outTransform.mShadowOffsetY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX - outTransform.mShadowOffsetX, rect.mY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX, rect.mY - outTransform.mShadowOffsetY, 0.001f +
            rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f, 1.0f, packedShadowColor, white,
            param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX + outTransform.mShadowOffsetX, rect.mY +
            outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f,
            1.0f, packedShadowColor, white, param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX + outTransform.mShadowOffsetX, rect.mY -
            outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f,
            1.0f, packedShadowColor, white, param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX - outTransform.mShadowOffsetX, rect.mY -
            outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f,
            1.0f, packedShadowColor, white, param.mBlend, 1);
        DrawHelper::instance_->DrawD2UV(rect.mX - outTransform.mShadowOffsetX, rect.mY +
            outTransform.mShadowOffsetY, 0.001f + rect.mZ, rect.mWidth, rect.mHeight, 0.0f, 0.0f, 1.0f,
            1.0f, packedShadowColor, white, param.mBlend, 1);
    }
}

} // namespace atn
