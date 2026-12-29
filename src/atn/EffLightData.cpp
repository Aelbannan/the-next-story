// The lights of an effect. The name of the file is descriptive, that of the class is in LastWorld_tools.rso.
#include "atn/EffSystem.h"
#include "atn/MatrixUtil.h"

namespace atn {
namespace eff {

// Curves of an EffectLightParam.
enum LightCurveKind {
    LIGHT_CURVE_POSITION = 0,
    LIGHT_CURVE_SCALE = 3,
    LIGHT_CURVE_COLOR = 5
};

// Bits of NB_EFF::mLightCurveFlags.
enum LightCurveFlag {
    LIGHT_CURVE_FLAG_POSITION = 1,
    LIGHT_CURVE_FLAG_SCALE = 2,
    LIGHT_CURVE_FLAG_COLOR = 4
};

// 0x80237CF0, name descriptive: value of a curve at a time from 0 to 1, the same as
// eff::CalcCurve for the other elements
float CalcLightCurve(int kind, int index, const NB_EFF* sub, float time, float value, int multiply) {
    float result = 0.0f;
    const EffectCurveKey* keys = sub->mLightCurves[index].mCurves[kind].mKeys;
    unsigned int num = sub->mLightCurves[index].mCurves[kind].mNum;
    for (unsigned int i = 0; i < num - 1; i++) {
        const EffectCurveKey& from = keys[i];
        const EffectCurveKey& to = keys[i + 1];
        float ratio = (time - from.mTime) / (to.mTime - from.mTime);
        if (ratio >= 0.0f && ratio <= 1.0f) {
            result = ratio * (to.mValue - from.mValue) + from.mValue;
            break;
        }
    }
    if (multiply) {
        result *= 1.0f + value;
    } else {
        result += value;
    }
    return result;
}

// 0x80237DA8, name descriptive: values of an element at a time, 0 if it is not running then
int CalcLightElement(const NB_EFF* sub, const EffectLightParam* param, float time, Vector3* position, float* scale,
                     Color* color) {
    const EffectLightParam::Key& from = param->mKeys[0];
    const EffectLightParam::Key& to = param->mKeys[2];
    float start = from.mFrame;
    float end = to.mFrame;
    float ratio;
    if (to.mFrame == 0) {
        ratio = 0.0f;
    } else {
        if (start >= end) {
            return 0;
        }
        ratio = (time - start) / (end - start);
        if (ratio <= 0.0f || ratio > 1.0f) {
            return 0;
        }
    }
    int index = param - sub->mLights;
    if ((sub->mLightCurveFlags[index] & LIGHT_CURVE_FLAG_POSITION) != LIGHT_CURVE_FLAG_POSITION) {
        position->x = ratio * (to.mPosition.x - from.mPosition.x) + from.mPosition.x;
        position->y = ratio * (to.mPosition.y - from.mPosition.y) + from.mPosition.y;
        position->z = ratio * (to.mPosition.z - from.mPosition.z) + from.mPosition.z;
    } else {
        position->x = CalcLightCurve(LIGHT_CURVE_POSITION, index, sub, ratio, 0.0f, 0);
        position->y = CalcLightCurve(LIGHT_CURVE_POSITION + 1, index, sub, ratio, 0.0f, 0);
        position->z = CalcLightCurve(LIGHT_CURVE_POSITION + 2, index, sub, ratio, 0.0f, 0);
    }
    if ((sub->mLightCurveFlags[index] & LIGHT_CURVE_FLAG_SCALE) != LIGHT_CURVE_FLAG_SCALE) {
        *scale = Interpolate(from.mScale, to.mScale, ratio);
    } else {
        *scale = CalcLightCurve(LIGHT_CURVE_SCALE, index, sub, ratio, 0.0f, 0);
    }
    if ((sub->mLightCurveFlags[index] & LIGHT_CURVE_FLAG_COLOR) != LIGHT_CURVE_FLAG_COLOR) {
        color->a = ratio * (to.mColor.a - from.mColor.a) + from.mColor.a;
        color->r = ratio * (to.mColor.r - from.mColor.r) + from.mColor.r;
        color->g = ratio * (to.mColor.g - from.mColor.g) + from.mColor.g;
        color->b = ratio * (to.mColor.b - from.mColor.b) + from.mColor.b;
    } else {
        color->r = CalcLightCurve(LIGHT_CURVE_COLOR, index, sub, ratio, 0.0f, 0);
        color->g = CalcLightCurve(LIGHT_CURVE_COLOR + 1, index, sub, ratio, 0.0f, 0);
        color->b = CalcLightCurve(LIGHT_CURVE_COLOR + 2, index, sub, ratio, 0.0f, 0);
        color->a = CalcLightCurve(LIGHT_CURVE_COLOR + 3, index, sub, ratio, 0.0f, 0);
    }
    if ((param->mFlags & EffectLightParam::FLAG_NEGATIVE_COLOR) != 0) {
        color->r = -color->r;
        color->g = -color->g;
        color->b = -color->b;
        color->a = -color->a;
    }
    return 1;
}

// 0x802380D4
void NB_EFF_DIRECTOR::UpdateLights(float step) {
    for (int i = 0; i < mLightNum; i++) {
        mLights[i].Update(step);
    }
}

// 0x80238148
EffLightData::EffLightData()
    : mSub(0), mEmitterSub(0), mId(0), mIndex(0), mTime(0.0f), mIsStopping(0), mFadeType(0), mFadeSpeed(0.0f),
      mFade(0.0f), mKey(0), mGroup(0), mInfoId(0), mFlags(0), mDirector(0), mIsPaused(0) {
    mMatrix.SetIdentity();
}

// 0x802381D8
EffLightData::~EffLightData() {}

// 0x80238218
void EffLightData::Update(float step) {
    if (mSub == 0 || (mFlags & NB_EMIT::FLAG_STOPPED) == NB_EMIT::FLAG_STOPPED || mIsPaused != 0) {
        return;
    }
    mTime += step;
    if ((mFlags & NB_EMIT::FLAG_HIDDEN) == NB_EMIT::FLAG_HIDDEN) {
        return;
    }
    if (mTime > mEmitterSub->mLights[mIndex].mKeys[2].mFrame && mEmitterSub->mLights[mIndex].mKeys[2].mFrame != 0) {
        Clear();
        return;
    }
    Vector3 position;
    Color color;
    float scale;
    if (!CalcLightElement(mEmitterSub, &mEmitterSub->mLights[mIndex], mTime, &position, &scale, &color)) {
        return;
    }
    CalcWorldValues(&position, &scale, &color);
    if (mIsStopping != 0) {
        if (mFade >= 1.0f) {
            Clear();
            return;
        }
        switch (mFadeType) {
            case 0:
                scale *= 1.0f - mFade;
                break;
            case 1:
                color.r *= 1.0f - mFade;
                color.g *= 1.0f - mFade;
                color.b *= 1.0f - mFade;
                break;
        }
        mFade += mFadeSpeed;
    }
}

// 0x802383D8
int EffLightData::Start(NB_EFF_DIRECTOR* director, const NB_EMIT* emitter, int index) {
    if (mSub != 0) {
        return 0;
    }
    // BUG: after the test above mSub is always 0, so nothing is ever started.
    if (mSub == 0) {
        return 0;
    }
    mEmitterSub = emitter->mSub;
    mId = emitter->mId;
    mKind = director->mKind;
    mLocator = emitter->mLocator;
    mMatrix = emitter->mMatrix;
    mScale = emitter->mScale;
    mSpeed = emitter->mSpeed;
    mIndex = index;
    mTime = 0.0f;
    mIsStopping = 0;
    mFlags = 0;
    mIsPaused = 0;
    Vector3 position;
    Color color;
    float scale;
    const EffectLightParam* param = &emitter->mSub->mLights[index];
    if (!CalcLightElement(emitter->mSub, param, param->mKeys[0].mFrame + 1.0f, &position, &scale, &color)) {
        position.x = position.y = position.z = 0.0f;
        scale = 0.0f;
        color.r = color.g = color.b = 0.0f;
        color.a = 0.0f;
    }
    CalcWorldValues(&position, &scale, &color);
    mDirector = director;
    return 1;
}

// 0x80238560
void EffLightData::Clear() {
    mSub = 0;
    mEmitterSub = 0;
    mId = 0;
    mIndex = 0;
    mTime = 0.0f;
    mIsStopping = 0;
    mFlags = 0;
}

// 0x80238588: brings the values from the space of the locator into the world
void EffLightData::CalcWorldValues(Vector3* position, float* scale, Color* color) {
    Matrix3x4 matrix;
    Vector3 origin;
    CalcLocatorMatrix(&mLocator, &mMatrix, &matrix, &origin, 0);
    // BUG: written behind the matrix. The translation is not in a fourth row, so it stays and is added twice.
    matrix.m[3][0] = matrix.m[3][1] = matrix.m[3][2] = 0.0f;
    position->Transform(matrix);
    *position += origin;
    *scale *= mScale;
    color->a /= 255.0f;
    color->r /= 255.0f;
    color->g /= 255.0f;
    color->b /= 255.0f;
    if (mTime >= mLocator.mLife && mLocator.mLife != 0) {
        mLocator.mType = Locator::TYPE_NONE;
        mMatrix = matrix;
        mLocator.mLife = 0;
    }
}

}  // namespace eff
}  // namespace atn
