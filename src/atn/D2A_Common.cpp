#include "atn/D2A_Common.h"
#include "atn/D2A_Data.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/ParseByteCode.h"

#include <stdio.h>

namespace atn {

D2A_Common::D2A_Common(D2A_Data* data, int index)
    : mCrc(0), mIndex(index), mParentIndex(0), mShadowKind(DrawHelper::SHADOW_NONE), mFlags(0), mCenterX(0.0f),
      mCenterY(0.0f), mData(data),
      mParent(0) {
    char name[32];
    mStartFrame = 0.0f;
    mEndFrame = 60.0f;

    sprintf(name, "pos%04d\0", index);
    mPos.mCrc = crc32(name);
    mPos.mKeys[0].SetKeyValue(0, 10.0f, 1);
    mPos.mKeys[1].SetKeyValue(0, 10.0f, 1);
    mPos.mKeys[2].SetKeyValue(0, 30.0f, 1);
    mPos.mKeys[3].SetKeyValue(0, 30.0f, 1);
    mPos.mKeys[4].SetKeyValue(0, 0.0f, 1);
    mPos.Update(0);

    sprintf(name, "col%04d\0", index);
    mColor.mCrc = crc32(name);
    mColor.mKeys[0].SetKeyValue(0, 255.0f, 1);
    mColor.mKeys[1].SetKeyValue(0, 255.0f, 1);
    mColor.mKeys[2].SetKeyValue(0, 255.0f, 1);
    mColor.mKeys[3].SetKeyValue(0, 255.0f, 1);
    mColor.Update(0);

    sprintf(name, "rot%04d\0", index);
    mRotate.mCrc = crc32(name);
    mRotate.mKeys[0].SetKeyValue(0, 0.0f, 1);
    mRotate.Update(0);

    sprintf(name, "blend%04d\0", index);
    mBlend.mCrc = crc32(name);
    mBlend.mKeys[0].SetKeyValue(0, 0, 1);
    mBlend.Update(0);

    sprintf(name, "sdw_col%04d\0", index);
    mShadowColor.mCrc = crc32(name);
    mShadowColor.mKeys[0].SetKeyValue(0, 255.0f, 1);
    mShadowColor.mKeys[1].SetKeyValue(0, 255.0f, 1);
    mShadowColor.mKeys[2].SetKeyValue(0, 255.0f, 1);
    mShadowColor.mKeys[3].SetKeyValue(0, 255.0f, 1);
    mShadowColor.Update(0);

    sprintf(name, "sdw_ofs%04d\0", index);
    mShadowLength.mCrc = crc32(name);
    mShadowLength.mKeys[0].SetKeyValue(0, 1.0f, 1);
    mShadowLength.Update(0);
}

D2A_Common::~D2A_Common() {
    if (mData != 0) {
        mData->mVars.RemoveVariable(&mPos);
        mData->mVars.RemoveVariable(&mColor);
        mData->mVars.RemoveVariable(&mRotate);
        mData->mVars.RemoveVariable(&mBlend);
        mData->mVars.RemoveVariable(&mShadowColor);
        mData->mVars.RemoveVariable(&mShadowLength);
    }
}

void D2A_Common::AddCommonVariables() {
    if (mData == 0) {
        return;
    }
    mData->mVars.AddVariable(&mPos);
    mData->mVars.AddVariable(&mColor);
    mData->mVars.AddVariable(&mRotate);
    mData->mVars.AddVariable(&mBlend);
    mData->mVars.AddVariable(&mShadowColor);
    mData->mVars.AddVariable(&mShadowLength);
}

void D2A_Common::Update() {
}

void D2A_Common::SetParent(D2A_Common* parent) {
    mParent = parent;
    if (mParent != 0) {
        mParentIndex = mParent->mIndex;
    }
}

void D2A_Common::CalcPlacement(D2ARect* rect, Color* color, D2AParam* param, D2AOutTransform* outTransform) {
    D2ARect parentRect;
    Color parentColor;
    D2AParam parentParam;
    D2AOutTransform parentTransform;

    rect->mX = mPos.mValues[0];
    rect->mY = mPos.mValues[1];
    rect->mWidth = mPos.mValues[2];
    rect->mHeight = mPos.mValues[3];
    rect->mZ = mPos.mValues[4];

    color->a = mColor.mValues[0];
    color->r = mColor.mValues[1];
    color->g = mColor.mValues[2];
    color->b = mColor.mValues[3];

    param->mRotate = mRotate.mValues[0];
    param->mBlend = mBlend.mValues[0];

    outTransform->mColor.a = mShadowColor.mValues[0];
    outTransform->mColor.r = mShadowColor.mValues[1];
    outTransform->mColor.g = mShadowColor.mValues[2];
    outTransform->mColor.b = mShadowColor.mValues[3];
    outTransform->mShadowOffsetX = mShadowLength.mValues[0];
    outTransform->mShadowOffsetY = mShadowLength.mValues[0];

    if (mParent != 0) {
        mParent->CalcPlacement(&parentRect, &parentColor, &parentParam, &parentTransform);

        rect->mX = rect->mX * parentRect.mWidth;
        rect->mY = rect->mY * parentRect.mHeight;
        rect->mWidth = rect->mWidth * parentRect.mWidth;
        rect->mHeight = rect->mHeight * parentRect.mHeight;
        color->a = color->a * parentColor.a;

        Vector3 pos(rect->mX, rect->mY, 0.0f);
        Matrix3x4 matrix = RotMatrix('z', math::DegreeToRadian(parentParam.mRotate));
        pos.Transform(matrix);
        rect->mX = pos.x;
        rect->mY = pos.y;
        rect->mX = rect->mX + parentRect.mX;
        rect->mY = rect->mY + parentRect.mY;
    }

    if (mPosFormulas[0].mCode != 0) rect->mX = ParseByteCode::Calculate(mPosFormulas[0].mCode, rect->mX);
    if (mPosFormulas[1].mCode != 0) rect->mY = ParseByteCode::Calculate(mPosFormulas[1].mCode, rect->mY);
    if (mPosFormulas[2].mCode != 0) rect->mWidth = ParseByteCode::Calculate(mPosFormulas[2].mCode, rect->mWidth);
    if (mPosFormulas[3].mCode != 0) rect->mHeight = ParseByteCode::Calculate(mPosFormulas[3].mCode, rect->mHeight);
    if (mPosFormulas[4].mCode != 0) rect->mZ = ParseByteCode::Calculate(mPosFormulas[4].mCode, rect->mZ);
    if (mColorFormulas[0].mCode != 0) {
        color->a = ParseByteCode::Calculate(mColorFormulas[0].mCode, color->a) / 255.0f;
    } else {
        color->a = color->a / 255.0f;
    }
    if (mColorFormulas[1].mCode != 0) {
        color->r = ParseByteCode::Calculate(mColorFormulas[1].mCode, color->r) / 255.0f;
    } else {
        color->r = color->r / 255.0f;
    }
    if (mColorFormulas[2].mCode != 0) {
        color->g = ParseByteCode::Calculate(mColorFormulas[2].mCode, color->g) / 255.0f;
    } else {
        color->g = color->g / 255.0f;
    }
    if (mColorFormulas[3].mCode != 0) {
        color->b = ParseByteCode::Calculate(mColorFormulas[3].mCode, color->b) / 255.0f;
    } else {
        color->b = color->b / 255.0f;
    }
    if (mRotateFormula.mCode != 0) param->mRotate = ParseByteCode::Calculate(mRotateFormula.mCode, param->mRotate);
    if (mParent != 0) rect->mZ = rect->mZ + parentRect.mZ;
}

void D2A_Common::Draw() {
}

int D2A_Common::CheckRange() const {
    if (mData != 0) {
        float value = mData->mFrame;
        if (mStartFrame <= value && value <= mEndFrame) {
            return 1;
        }
    }
    return 0;
}

void D2A_Common::Noop() {
}

void D2A_Common::Slot6() {
}

int D2A_Common::IsLoading() {
    return 0;
}

void D2A_Common::Slot2() {
}

void D2A_Common::AddVariables() {
    AddCommonVariables();
}

} // namespace atn
