#include "atn/Light.h"

#include <math.h>
#include <revolution/GX.h>

#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SceneChunk.h"

namespace atn {

Light::Light()
    : mChunk(0), mType(LIGHT_TYPE_NONE), mPosition(0.0f, 0.0f, 0.0f), mDirection(0.0f, 1.0f, 0.0f),
      mDistAttnFn(GX_DA_OFF), mRadius(0.0f), mColor(0.0f, 0.0f, 0.0f, 0.0f) {}

Light::Light(LightChunk* chunk) : mChunk(chunk), mType(chunk->mType) {
    SetFrame(0.0f);
}

void Light::SetDirectional(const Vector3& direction, const Color& color) {
    mType = LIGHT_TYPE_DIRECTIONAL;
    mDirection = direction.GetNormalize();
    mPosition = direction * -9999.0f;
    mColor = color;
    mDistAttnFn = GX_DA_OFF;
}

void Light::SetPoint(const Vector3& position, float radius, const Color& color) {
    mType = LIGHT_TYPE_POINT;
    mPosition = position;
    mRadius = radius;
    mRefBrightness = 0.02f;
    mRadius2 = mRadius;
    mColor = color;
    mDistAttnFn = GX_DA_MEDIUM;
}

void Light::SetSpot(const Vector3& position, const Vector3& direction, float radius, float angle,
                    const Color& color) {
    mType = LIGHT_TYPE_SPOT;
    mPosition = position;
    mDirection = direction;
    mRadius = radius;
    mRefBrightness = 0.02f;
    mRadius2 = mRadius;
    mAngle = angle;
    mColor = color;
    mDistAttnFn = GX_DA_MEDIUM;
}

// Larger root of a * x * x + b * x + c = 0. The name is descriptive.
static inline float SolveQuadratic(float a, float b, float c) {
    float b2 = b * b;
    float ac4 = 4.0f * a * c;
    float divisor = 2.0f * a;
    return (-b + (float)sqrt(b2 - ac4)) / divisor;
}

void Light::SetFrame(float frame) {
    if (mChunk == 0) {
        return;
    }
    float x = GetCurveValue(mChunk->mCurves[0], frame);
    float y = GetCurveValue(mChunk->mCurves[1], frame);
    float z = GetCurveValue(mChunk->mCurves[2], frame);
    float targetX = GetCurveValue(mChunk->mCurves[3], frame);
    float targetY = GetCurveValue(mChunk->mCurves[4], frame);
    float targetZ = GetCurveValue(mChunk->mCurves[5], frame);
    Vector3 position(x, y, z);
    Vector3 target(targetX, targetY, targetZ);
    Vector3 direction = (target - position).GetNormalize();
    mPosition = position;
    mDirection = direction;
    float r = GetCurveValue(mChunk->mCurves[6], frame) / 255.0f;
    float g = GetCurveValue(mChunk->mCurves[7], frame) / 255.0f;
    float b = GetCurveValue(mChunk->mCurves[8], frame) / 255.0f;
    float a = GetCurveValue(mChunk->mCurves[9], frame) / 255.0f;
    mColor = Color(r, g, b, a);
    if (mType == LIGHT_TYPE_SPOT) {
        mAngle = GetCurveValue(mChunk->mCurves[14], frame);
    }
    if (mType != LIGHT_TYPE_SPOT && mType != LIGHT_TYPE_POINT) {
        return;
    }
    mDistAttnFn = GX_DA_MEDIUM;
    mRadius2 = GetCurveValue(mChunk->mCurves[15], frame);
    mRefBrightness = GetCurveValue(mChunk->mCurves[16], frame);
    float a2, a1, a0;
    CalcAttenuation(&a0, &a1, &a2);
    // Distance where the brightness is down to 0.02.
    float linear = 0.02f * a1;
    float square = 0.02f * a2;
    mRadius = fabsf(SolveQuadratic(square, linear, 0.02f - 1.0f));
}

void Light::DrawDebug() {
    switch (mType) {
        case LIGHT_TYPE_POINT:
            DrawHelper::instance_->DrawLineSphere(mPosition, GetRadius(), 0.0f, mColor.ToArgb());
            break;
        case LIGHT_TYPE_SPOT:
            DrawHelper::instance_->DrawCone(mPosition, mDirection, 2.0f * GetRadius(), mAngle, 0.0f, mColor.ToArgb());
            break;
    }
}

void Light::CalcAttenuation(float* a0, float* a1, float* a2) const {
    float distance = mRadius2;
    float brightness = mRefBrightness;
    switch (mDistAttnFn) {
        case GX_DA_GENTLE:
            *a0 = 1.0f;
            *a1 = (1.0f - brightness) / (brightness * distance);
            *a2 = 0.0f;
            break;
        case GX_DA_MEDIUM:
            *a0 = 1.0f;
            *a1 = 0.5f * (1.0f - brightness) / (brightness * distance);
            *a2 = 0.5f * (1.0f - brightness) / (brightness * distance * distance);
            break;
        case GX_DA_STEEP:
            *a0 = 1.0f;
            *a1 = 0.0f;
            *a2 = (1.0f - brightness) / (brightness * distance * distance);
            break;
        default:
            *a0 = 1.0f;
            *a1 = 0.0f;
            *a2 = 0.0f;
            break;
    }
}

// Removed by the linker. Reconstructed from the -1.0f at 0x80880B24, between the constants of CalcAttenuation and
// CreateLightObj, as the counterpart of CalcAttenuation: that one has the coefficients of GXInitLightDistAttn, this one those
// of GXInitLightSpot. The other constants of the formulas have an earlier user in this file or none at all, and those the
// linker removed. The name and body are not proven.
void Light::CalcSpotAttenuation(int spotFn, float* a0, float* a1, float* a2) const {
    float angle = mAngle;
    if (angle <= 0.0f || angle > 90.0f) {
        spotFn = GX_SP_OFF;
    }
    float cosine = cosf((float)M_PI * angle / 180.0f);
    float square = (1.0f - cosine) * (1.0f - cosine);
    switch (spotFn) {
        case GX_SP_FLAT:
            *a0 = -1000.0f * cosine;
            *a1 = 1000.0f;
            *a2 = 0.0f;
            break;
        case GX_SP_COS:
            *a0 = -cosine / (1.0f - cosine);
            *a1 = 1.0f / (1.0f - cosine);
            *a2 = 0.0f;
            break;
        case GX_SP_COS2:
            *a0 = 0.0f;
            *a1 = -cosine / (1.0f - cosine);
            *a2 = 1.0f / (1.0f - cosine);
            break;
        case GX_SP_SHARP:
            *a0 = cosine * (cosine - 2.0f) / square;
            *a1 = 2.0f / square;
            *a2 = -1.0f / square;
            break;
        case GX_SP_RING1:
            *a0 = -4.0f * cosine / square;
            *a1 = 4.0f * (1.0f + cosine) / square;
            *a2 = -4.0f / square;
            break;
        case GX_SP_RING2:
            *a0 = 1.0f - 2.0f * cosine * cosine / square;
            *a1 = 4.0f * cosine / square;
            *a2 = -2.0f / square;
            break;
        default:
            *a0 = 1.0f;
            *a1 = 0.0f;
            *a2 = 0.0f;
            break;
    }
}

void Light::CreateLightObj(GXLightObj* object, const Matrix3x4& view) const {
    GXInitLightColor(object, mColor);
    Vector3 position = mPosition;
    if (mType == LIGHT_TYPE_DIRECTIONAL) {
        position = -mDirection * 1000000.0f;
    }
    position.Transform(view);
    GXInitLightPos(object, position.x, position.y, position.z);
    switch (mType) {
        case LIGHT_TYPE_POINT:
            GXInitLightAttn(object, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            GXInitLightDistAttn(object, mRadius, 0.07f, GX_DA_MEDIUM);
            break;
        case LIGHT_TYPE_SPOT: {
            Vector3 direction = mDirection;
            // BUG: not brought into the view space as the position is.
            GXInitLightDir(object, direction.x, direction.y, direction.z);
            GXInitLightSpot(object, mAngle, GX_SP_COS);
            GXInitLightDistAttn(object, 1.0f, 0.07f, GX_DA_OFF);
            break;
        }
        case LIGHT_TYPE_DIRECTIONAL:
            GXInitLightAttn(object, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            GXInitLightDistAttn(object, 1.0f, 0.07f, GX_DA_OFF);
            break;
    }
}

void Light::AddMindows(MindowsFolder* folder) {
    switch (mType) {
        case LIGHT_TYPE_POINT:
            folder->AddVector3("Position", &mPosition, -10000.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddFloat("Radius", &mRadius, 0.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddFloat("Radius2", &mRadius2, 0.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddFloat("Color R", &mColor.r, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color G", &mColor.g, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color B", &mColor.b, 0.0f, 1.0f, 0.01f, 0, 0);
            break;
        case LIGHT_TYPE_SPOT:
            folder->AddVector3("Position", &mPosition, -10000.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddVector3("Direction", &mDirection, -1.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Length", &mRadius, 0.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddFloat("Length2", &mRadius2, 0.0f, 10000.0f, 1.0f, 0, 0);
            folder->AddFloat("Angle", &mAngle, 0.0f, 360.0f, 1.0f, 0, 0);
            folder->AddFloat("Color R", &mColor.r, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color G", &mColor.g, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color B", &mColor.b, 0.0f, 1.0f, 0.01f, 0, 0);
            break;
        case LIGHT_TYPE_DIRECTIONAL:
            folder->AddVector3("Direction", &mDirection, -1.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color R", &mColor.r, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color G", &mColor.g, 0.0f, 1.0f, 0.01f, 0, 0);
            folder->AddFloat("Color B", &mColor.b, 0.0f, 1.0f, 0.01f, 0, 0);
            break;
    }
}

}  // namespace atn
