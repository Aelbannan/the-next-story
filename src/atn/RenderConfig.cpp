#include "atn/RenderConfig.h"

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/GraphicsDevice.h"
#include "atn/Mindows.h"
#include "atn/StringUtil.h"

#include <stdio.h>
#include <string.h>

namespace atn {

RenderConfig* RenderConfig::instance_;

void RenderConfig::Create() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_6, "", "", 0) RenderConfig;
    }
}

RenderConfig::RenderConfig()
    : mClearColor(0.0f, 0.0f, 0.0f, 1.0f), mSimpleShaders(0), mShadowDebug(0), mCasterAabb(1), mSelfShadow(0),
      mGenerateFrustum(1), mEnableCoverage(1), mForceCoverage(0), mDebugCoverage(0), mCullShadowShaders(1), mBias(0),
      mMapWidth(GraphicsDevice::Order()->GetWidth()), mMapHeight(GraphicsDevice::Order()->GetHeight()),
      mMaxZ(200.0f), mMinZ(-200.0f), mMaxY(200.0f), mMinY(-200.0f), mMaxX(200.0f), mMinX(-200.0f), mLodBias(2),
      mShadowClamp(1), mClamp(10.0f), mForceDepth(0), mForceProject(0), mSimpleProject(1), mAabbBias(10.0f), mFog(),
      mShaderDist(0.0f), mShaderBias(0),
      mNodeArea(200.0f), mNodeDebug(0), mCameraNearClip(1.0f), mCameraFarClip(5000.0f), mShowGpuInfo(0),
      mGpuInfoDepth(2), mOcclusionEnabled(1), mOcclusionAabb(1), mOcclusionZBias(0.0001f), mOcclusionDebug(0),
      mOcclusionDebugModel(0), mOcclusionDebug3D(0), mUnk1E8(6), mOcclusionCullDist(1000.0f),
      mOcclusionCullArea(25.0f),
      mOcclusionModelArea(50.0f), mOcclusionScale(1.0f, 1.0f, 1.0f), mDeltaShader(1), mForceLightingOff(0),
      mTexAnisotropy(1), mTexEdgeFilter(1), mTexMipBias(0.0f), mForceNoMips(0), mShowMips(0), mBloomDepth(0.0f),
      mDofDepth(0.0f), mCloudsEnabled(1), mCloudSize(256.0f), mCloudSpeedX(0.5f), mCloudSpeedY(0.5f),
      mViewReflection(0), mUnk30C(0), mUnk310(0), mUnk314(320), mUnk318(224), mViewMask(0), mViewMaskFull(0),
      mDeferred(1), mDeferredSort(1), mMaterialDelta(1), mFrameSpeed(1.0f), mCacheMode(CACHE_MODE_4X128), mUnk3D0(0),
      mUnk3D4(0),
      mUnk3D8(0.0f), mShadowLod(1), mFps15(0), m2DBlurWidth(0.5f), m2DBlurHeight(0.5f), m2DBlurAngle(0.0f) {
    mLodDistance[0] = 40.0f;
    mLodDistance[1] = 120.0f;
    mLodDistance[2] = 250.0f;
    mNoMotion = 400.0f;
    mHalfMotion = 150.0f;
    mHalfRate = 2;
    mDof.mWidth = GraphicsDevice::Order()->GetWidth() / 2;
    mDof.mHeight = GraphicsDevice::Order()->GetHeight() / 2;

    mFolder = mMindows.CreateFolder("Render");
    MindowsFolder* debugFolder = mFolder->AddFolder("Debug");
    MindowsFolder* filterFolder = debugFolder->AddFolder("VFilter");
    debugFolder->AddBool("ScreenShot", &mDebugParam.mScreenShot, 0, 0);
    debugFolder->AddBool("Fps15", &mFps15, 0, 0);
    debugFolder->AddInt("CacheMode", &mCacheMode, 0, 2, 1, 0, 0);
    debugFolder->AddInt("Gamma", &mDebugParam.mDispCopyGamma, 0, 2, 1, 0, 0);
    debugFolder->AddInt("Gamma", &mDebugParam.mGamma, 1, 30, 1, 0, 0);
    debugFolder->AddFloat("Camera Near", &mCameraNearClip, 1.0f, 10000.0f, 1.0f, 0, 0);
    debugFolder->AddFloat("Camera Far", &mCameraFarClip, 1.0f, 10000.0f, 1.0f, 0, 0);
    debugFolder->AddBool("Deferred", &mDeferred, 0, 0);
    debugFolder->AddBool("DeferredSort", &mDeferredSort, 0, 0);
    debugFolder->AddBool("Material Delta", &mMaterialDelta, 0, 0);
    mFilter = 1;
    mVerticalFilter[0] = 8;
    mVerticalFilter[1] = 8;
    mVerticalFilter[2] = 10;
    mVerticalFilter[3] = 12;
    mVerticalFilter[4] = 10;
    mVerticalFilter[5] = 8;
    mVerticalFilter[6] = 8;
    mVerticalFilterSum = 64;
    filterFolder->AddBool("Filter", &mFilter, 0, 0);
    filterFolder->AddInt("-3", &mVerticalFilter[0], 0, 63, 1, 0, 0);
    filterFolder->AddInt("-2", &mVerticalFilter[1], 0, 63, 1, 0, 0);
    filterFolder->AddInt("-1", &mVerticalFilter[2], 0, 63, 1, 0, 0);
    filterFolder->AddInt(" 0", &mVerticalFilter[3], 0, 63, 1, 0, 0);
    filterFolder->AddInt(" 1", &mVerticalFilter[4], 0, 63, 1, 0, 0);
    filterFolder->AddInt(" 2", &mVerticalFilter[5], 0, 63, 1, 0, 0);
    filterFolder->AddInt(" 3", &mVerticalFilter[6], 0, 63, 1, 0, 0);
    filterFolder->AddInt("SUM", &mVerticalFilterSum, 0, 999, 1, 0, 0);
    debugFolder->AddBool("View Reflection", &mViewReflection, 0, 0);
    debugFolder->AddBool("View Mask", &mViewMask, 0, 0);
    debugFolder->AddBool("View Mask Full", &mViewMaskFull, 0, 0);
    debugFolder->AddBool("Disable LightMap", &mDebugParam.mDisableLightMap, 0, 0);
    debugFolder->AddBool("Disable Fog", &mDebugParam.mDisableFog, 0, 0);
    debugFolder->AddBool("Simple Shaders", &mSimpleShaders, 0, 0);
    debugFolder->AddBool("Delta Shader", &mDeltaShader, 0, 0);
    debugFolder->AddBool("DrawLight", &mDebugParam.mDrawLight, 0, 0);
    debugFolder->AddBool("Force Lighting Off", &mForceLightingOff, 0, 0);
    debugFolder->AddBool("UnuseModelFrustum", &mDebugParam.mUnuseModelFrustum, 0, 0);
    debugFolder->AddBool("Show GPU Info", &mShowGpuInfo, 0, 0);
    debugFolder->AddInt("GPU Info Depth", &mGpuInfoDepth, 0, 10, 1, 0, 0);
    debugFolder->AddBool("DrawModelBone", &mDebugParam.mDrawModelBone, 0, 0);
    debugFolder->AddBool("DrawModelBounding", &mDebugParam.mDrawModelBounding, 0, 0);
    debugFolder->AddBool("ModelDrawOff", &mDebugParam.mModelDrawOff, 0, 0);
    debugFolder->AddBool("DrawSafeArea", &mDebugParam.mDrawSafeArea, 0, 0);
    debugFolder->AddBool("Draw4:3Area", &mDebugParam.mDraw43Area, 0, 0);
    debugFolder->AddBool("Wireframe", &mDebugParam.mWireframe, 0, 0);
    debugFolder->AddFloat("FrameSpeed", &mFrameSpeed, 0.1f, 100.0f, 0.1f, 0, 0);

    MindowsFolder* effectFolder = mFolder->AddFolder("PostFX");

    MindowsFolder* textureFolder = mFolder->AddFolder("Textures");
    textureFolder->AddBool("Force No Mips", &mForceNoMips, 0, 0);
    textureFolder->AddBool("Show Mips", &mShowMips, 0, 0);
    textureFolder->AddInt("Aniso", &mTexAnisotropy, 0, 3, 1, 0, 0);
    textureFolder->AddBool("Edge Filter", &mTexEdgeFilter, 0, 0);
    textureFolder->AddFloat("Mip Bias", &mTexMipBias, -10.0f, 10.0f, 0.01f, 0, 0);

    MindowsFolder* lodFolder = mFolder->AddFolder("LOD");
    lodFolder->AddFloat("Distance 1", &mLodDistance[0], -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddFloat("Distance 2", &mLodDistance[1], -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddFloat("Distance 3", &mLodDistance[2], -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddFloat("No Motion", &mNoMotion, -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddFloat("Half Motion", &mHalfMotion, -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddInt("Half Rate", &mHalfRate, 1, 1000, 1, 0, 0);
    lodFolder->AddFloat("Shader Dist", &mShaderDist, -1000.0f, 1000.0f, 0.5f, 0, 0);
    lodFolder->AddInt("Shader Bias", &mShaderBias, -10, 10, 1, 0, 0);
    lodFolder->AddFloat("Node Area", &mNodeArea, 0.0f, 10000.0f, 1.0f, 0, 0);
    lodFolder->AddBool("Node Debug", &mNodeDebug, 0, 0);

    MindowsFolder* occlusionFolder = mFolder->AddFolder("Occlusion");
    occlusionFolder->AddBool("Enabled", &mOcclusionEnabled, 0, 0);
    occlusionFolder->AddBool("Enabled AABB", &mOcclusionAabb, 0, 0);
    occlusionFolder->AddFloat("ZBias", &mOcclusionZBias, -1000.0f, 1000.0f, 0.01f, 0, 0);
    occlusionFolder->AddBool("Debug Enabled", &mOcclusionDebug, 0, 0);
    occlusionFolder->AddBool("Debug Enabled 3D", &mOcclusionDebug3D, 0, 0);
    occlusionFolder->AddBool("Debug Model", &mOcclusionDebugModel, 0, 0);
    occlusionFolder->AddVector3("Scale", &mOcclusionScale, 0.0f, 10.0f, 0.001f, 0, 0);
    occlusionFolder->AddFloat("Model Area", &mOcclusionModelArea, 0.0f, 10000.0f, 5.0f, 0, 0);
    occlusionFolder->AddFloat("Cull Dist", &mOcclusionCullDist, 0.0f, 10000.0f, 5.0f, 0, 0);
    occlusionFolder->AddFloat("Cull Area", &mOcclusionCullArea, 0.0f, 10000.0f, 5.0f, 0, 0);

    MindowsFolder* colorMatrixFolder = effectFolder->AddFolder("ColorMatrix");
    mColorMatrix.AddParams(colorMatrixFolder);

    mGamma.AddParams(effectFolder->AddFolder("Gamma"));

    MindowsFolder* godRayFolder = effectFolder->AddFolder("GodRay");
    mGodRay.AddParams(godRayFolder);

    MindowsFolder* bloomFolder = effectFolder->AddFolder("Bloom");
    bloomFolder->AddBool("*Bloom Enabled", &mBloom.mEnabled, 0, 0);
    bloomFolder->AddBool("Bloom Debug", &mBloom.mDebug, 0, 0);
    bloomFolder->AddColorRGBA("*Color 1", &mBloom.mColor[0], 0.0f, 1.0f, 0.01f, 0, 0);
    bloomFolder->AddColorRGBA("*Color 2", &mBloom.mColor[1], 0.0f, 1.0f, 0.01f, 0, 0);
    bloomFolder->AddColorRGBA("*Color 3", &mBloom.mColor[2], 0.0f, 1.0f, 0.01f, 0, 0);
    bloomFolder->AddInt("*Bias 1", &mBloom.mBias[0], 0, 2, 1, 0, 0);
    bloomFolder->AddInt("*Bias 2", &mBloom.mBias[1], 0, 2, 1, 0, 0);
    bloomFolder->AddInt("*Bias 3", &mBloom.mBias[2], 0, 2, 1, 0, 0);
    bloomFolder->AddInt("*Scale 1", &mBloom.mScale[0], 0, 3, 1, 0, 0);
    bloomFolder->AddInt("*Scale 2", &mBloom.mScale[1], 0, 3, 1, 0, 0);
    bloomFolder->AddInt("*Scale 3", &mBloom.mScale[2], 0, 3, 1, 0, 0);
    bloomFolder->AddFloat("*Blur Width", &mBloom.mBlurWidth, 0.0f, 10.0f, 0.1f, 0, 0);
    bloomFolder->AddFloat("*Blur Height", &mBloom.mBlurHeight, 0.0f, 10.0f, 0.1f, 0, 0);
    bloomFolder->AddInt("BloomSize", &mBloom.mSize, 1, 8, 1, 0, 0);
    bloomFolder->AddInt("Strength", &mBloom.mStrength, 0, 128, 1, 0, 0);
    bloomFolder->AddFloat("Strength Scale", &mBloom.mStrengthScale, 0.0f, 1.0f, 0.02f, 0, 0);
    bloomFolder->AddInt("Dark Steps", &mBloom.mDarkSteps, 0, 64, 1, 0, 0);
    bloomFolder->AddRadian("Blur Angle", &mBloom.mBlurAngle, -180.0f, 180.0f, 2.0f, 0, 0);
    bloomFolder->AddFloat("Kernel0", &mBloom.mKernel[0], 0.0f, 100.0f, 0.1f, 0, 0);
    bloomFolder->AddFloat("Kernel1", &mBloom.mKernel[1], 0.0f, 100.0f, 0.1f, 0, 0);
    bloomFolder->AddFloat("Kernel2", &mBloom.mKernel[2], 0.0f, 100.0f, 0.1f, 0, 0);
    bloomFolder->AddFloat("Kernel3", &mBloom.mKernel[3], 0.0f, 100.0f, 0.1f, 0, 0);
    bloomFolder->AddFloat("Kernel4", &mBloom.mKernel[4], 0.0f, 100.0f, 0.1f, 0, 0);

    MindowsFolder* dofFolder = effectFolder->AddFolder("DoF");
    dofFolder->AddBool("*Dof Enabled", &mDof.mEnabled, 0, 0);
    dofFolder->AddBool("Dof Debug", &mDof.mDebug, 0, 0);
    dofFolder->AddBool("Dof View", &mDof.mView, 0, 0);
    dofFolder->AddBool("Clear Far", &mDof.mClearFar, 0, 0);
    dofFolder->AddFloat("*Dof Start", &mDof.mStart, 0.0f, 100000.0f, 1.0f, 0, 0);
    dofFolder->AddFloat("*Dof End", &mDof.mEnd, 0.0f, 100000.0f, 1.0f, 0, 0);
    dofFolder->AddFloat("*Dof Near Start", &mDof.mNearStart, 0.0f, 100000.0f, 1.0f, 0, 0);
    dofFolder->AddFloat("*Dof Near End", &mDof.mNearEnd, 0.0f, 100000.0f, 1.0f, 0, 0);
    dofFolder->AddInt("*Width", &mDof.mWidth, 16, 320, 16, 0, 0);
    dofFolder->AddInt("*Height", &mDof.mHeight, 16, GraphicsDevice::Order()->GetHeight() / 2, 16, 0, 0);
    dofFolder->AddFloat("Blur Width", &mDof.mBlurWidth, 0.0f, 10.0f, 0.1f, 0, 0);
    dofFolder->AddFloat("Blur Height", &mDof.mBlurHeight, 0.0f, 10.0f, 0.1f, 0, 0);

    MindowsFolder* motionBlurFolder = effectFolder->AddFolder("MotionBlur");
    motionBlurFolder->AddBool("Enabled", &mMotionBlur.mEnabled, 0, 0);
    motionBlurFolder->AddBool("Debug", &mMotionBlur.mDebug, 0, 0);
    motionBlurFolder->AddBool("Frozen", &mMotionBlur.mFrozen, 0, 0);
    motionBlurFolder->AddFloat("Scale", &mMotionBlur.mScale, 0.0f, 100.0f, 0.1f, 0, 0);
    motionBlurFolder->AddFloat("Shift", &mMotionBlur.mShift, 0.0f, 100.0f, 0.1f, 0, 0);
    motionBlurFolder->AddBool("StartBlend", &mMotionBlur.mStartBlend, 0, 0);
    motionBlurFolder->AddBool("EndBlend", &mMotionBlur.mEndBlend, 0, 0);
    motionBlurFolder->AddFloat("StartBlendSpeed", &mMotionBlur.mStartBlendSpeed, 0.0f, 100.0f, 0.01f, 0, 0);
    motionBlurFolder->AddFloat("EndBlendSpeed", &mMotionBlur.mEndBlendSpeed, 0.0f, 100.0f, 0.01f, 0, 0);

    MindowsFolder* damageFolder = effectFolder->AddFolder("Damage");
    damageFolder->AddBool("Enabled", &mDamage.mEnabled, 0, 0);
    damageFolder->AddBool("Debug", &mDamage.mDebug, 0, 0);
    damageFolder->AddRadian("Angle", &mDamage.mAngle, -360.0f, 360.0f, 0.05f, 0, 0);
    damageFolder->AddFloat("Scale", &mDamage.mScale, -180.0f, 180.0f, 0.05f, 0, 0);
    damageFolder->AddFloat("Zoom", &mDamage.mZoom, -0.9999999f, 100.0f, 0.05f, 0, 0);
    damageFolder->AddColorRGBA("Color", &mDamage.mColor, 0.0f, 4.0f, 0.01f, 0, 0);

    MindowsFolder* rainFolder = effectFolder->AddFolder("Rain");
    mRain.AddParams(rainFolder);

    MindowsFolder* hazeFolder = effectFolder->AddFolder("Haze");
    mHaze.AddParams(hazeFolder);

    MindowsFolder* shadowFolder = mFolder->AddFolder("Shadow");
    shadowFolder->AddBool("Shadow LOD", &mShadowLod, 0, 0);
    mShadow.AddParams(shadowFolder);
    shadowFolder->AddBool("Shadow Debug", &mShadowDebug, 0, 0);
    shadowFolder->AddBool("No Depth", &mNoDepth, 0, 0);
    shadowFolder->AddBool("Force depth", &mForceDepth, 0, 0);
    shadowFolder->AddBool("Force project", &mForceProject, 0, 0);
    shadowFolder->AddBool("Simple project", &mSimpleProject, 0, 0);
    shadowFolder->AddFloat("AABB bias", &mAabbBias, 0.0f, 10000.0f, 0.01f, 0, 0);
    shadowFolder->AddBool("Shadow Clamp", &mShadowClamp, 0, 0);
    shadowFolder->AddFloat("Clamp", &mClamp, 1.0f, 1000.0f, 1.0f, 0, 0);
    shadowFolder->AddInt("Lod Bias", &mLodBias, 0, 5, 1, 0, 0);
    shadowFolder->AddBool("Caster AABB", &mCasterAabb, 0, 0);
    shadowFolder->AddBool("Generate Frustum", &mGenerateFrustum, 0, 0);
    shadowFolder->AddBool("Enable Coverage", &mEnableCoverage, 0, 0);
    shadowFolder->AddBool("Debug Coverage", &mDebugCoverage, 0, 0);
    shadowFolder->AddBool("Force Coverage", &mForceCoverage, 0, 0);
    shadowFolder->AddBool("Cull shadow shaders", &mCullShadowShaders, 0, 0);
    shadowFolder->AddInt("Map Width", &mMapWidth, 16, 640, 16, 0, 0);
    shadowFolder->AddInt("Map Height", &mMapHeight, 16, 528, 16, 0, 0);
    shadowFolder->AddFloat("Min X", &mMinX, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddFloat("Max X", &mMaxX, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddFloat("Min Y", &mMinY, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddFloat("Max Y", &mMaxY, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddFloat("Min Z", &mMinZ, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddFloat("Max Z", &mMaxZ, -5000.0f, 5000.0f, 10.0f, 0, 0);
    shadowFolder->AddBool("Use Depth Map", &mUseDepthMap, 0, 0);
    shadowFolder->AddBool("Self Shadow", &mSelfShadow, 0, 0);
    shadowFolder->AddInt("Bias", &mBias, -30000, 30000, 8, 0, 0);

    MindowsFolder* weatherFolder = mFolder->AddFolder("Weather");
    weatherFolder->AddBool("Clouds Enabled", &mCloudsEnabled, 0, 0);
    weatherFolder->AddFloat("Cloud Size", &mCloudSize, 1.0f, 100000.0f, 1.0f, 0, 0);
    weatherFolder->AddFloat("Cloud Speed X", &mCloudSpeedX, -10000.0f, 10000.0f, 1.0f, 0, 0);
    weatherFolder->AddFloat("Cloud Speed Y", &mCloudSpeedY, -10000.0f, 10000.0f, 1.0f, 0, 0);
    mFolder->AddColorRGB("ClearColor", &mClearColor, 0.0f, 1.0f, 0.01f, 0, 0);

    MindowsFolder* blur2DFolder = mFolder->AddFolder("2DBlur");
    blur2DFolder->AddFloat("Blur Width", &m2DBlurWidth, 0.0f, 10.0f, 0.1f, 0, 0);
    blur2DFolder->AddFloat("Blur Height", &m2DBlurHeight, 0.0f, 10.0f, 0.1f, 0, 0);
    blur2DFolder->AddRadian("Blur Angle", &m2DBlurAngle, -180.0f, 180.0f, 2.0f, 0, 0);
}

void RenderConfig::GodRay::AddParams(MindowsFolder* folder) {
    folder->AddBool("*Enabled", &mEnabled, 0, 0);
    folder->AddBool("Debug", &mDebug, 0, 0);
    folder->AddInt("*Mode", &mMode, 0, 2, 1, 0, 0);
    folder->AddBool("*Directional", &mDirectional, 0, 0);
    folder->AddVector3("*Position", &mPosition, -10000.0f, 10000.0f, 0.01f, 0, 0);
    folder->AddColorRGBA("*Color", &mColor, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("*BlurWidth", &mBlurWidth, -100.0f, 100.0f, 0.01f, 0, 0);
    folder->AddFloat("*BlurHeight", &mBlurHeight, -100.0f, 100.0f, 0.01f, 0, 0);
    folder->AddBool("Use Color", &mUseColor, 0, 0);
    folder->AddFloat("Radius", &mRadius, 0.0f, 1000.0f, 0.01f, 0, 0);
    folder->AddFloat("RadialScale", &mRadialScale, -100.0f, 100.0f, 0.01f, 0, 0);
    folder->AddInt("Iterations", &mIterations, 0, 64, 1, 0, 0);
}

void RenderConfig::GodRay::ReadCsv(CsvTab& csv) {
    mEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
    if (mEnabled != 0) {
        const char* cell = csv.GetNextCell();
        do {
            if (strcmp("COLOR", cell) == 0) {
                mColor.r = atof(csv.GetNextCell());
                mColor.g = atof(csv.GetNextCell());
                mColor.b = atof(csv.GetNextCell());
            } else if (strcmp("POS", cell) == 0) {
                mDirectional = 0;
                mPosition.x = atof(csv.GetNextCell());
                mPosition.y = atof(csv.GetNextCell());
                mPosition.z = atof(csv.GetNextCell());
            } else if (strcmp("DIR", cell) == 0) {
                mDirectional = 1;
                mPosition.x = atof(csv.GetNextCell());
                mPosition.y = atof(csv.GetNextCell());
                mPosition.z = atof(csv.GetNextCell());
            } else if (strcmp("SIZE", cell) == 0) {
                mBlurWidth = atof(csv.GetNextCell());
                mBlurHeight = atof(csv.GetNextCell());
            } else if (strcmp("MODE", cell) == 0) {
                cell = csv.GetNextCell();
                if (strcmp("POINT", cell) == 0) {
                    mMode = MODE_POINT;
                } else if (strcmp("DIRECTION", cell) == 0) {
                    mMode = MODE_DIRECTION;
                } else if (strcmp("CAMERA", cell) == 0) {
                    mMode = MODE_CAMERA;
                }
            } else {
                cell = csv.GetNextCell();
            }
        } while (strcmp("", cell) != 0);
    }
}

void RenderConfig::Rain::AddParams(MindowsFolder* folder) {
    folder->AddBool("Enabled", &mEnabled, 0, 0);
    folder->AddBool("Debug", &mDebug, 0, 0);
    folder->AddFloat("Rate", &mRate, 0.0f, 10.0f, 0.01f, 0, 0);
    folder->AddFloat("Warp", &mWarp, -100.0f, 100.0f, 0.01f, 0, 0);
}

void RenderConfig::Rain::ReadCsv(CsvTab& csv) {
    mEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
    if (mEnabled != 0) {
        const char* cell = csv.GetNextCell();
        do {
            if (strcmp("WARP", cell) == 0) {
                mWarp = atof(csv.GetNextCell());
            } else if (strcmp("RATE", cell) == 0) {
                mRate = atof(csv.GetNextCell());
            } else {
                cell = csv.GetNextCell();
            }
        } while (strcmp("", cell) != 0);
    }
}

void RenderConfig::Haze::AddParams(MindowsFolder* folder) {
    folder->AddBool("Enabled", &mEnabled, 0, 0);
    folder->AddBool("Debug", &mDebug, 0, 0);
    folder->AddFloat("Warp", &mWarp, -100.0f, 100.0f, 0.01f, 0, 0);
    folder->AddVector2("Scale", &mScale, 0.0f, 100.0f, 0.01f, 0, 0);
    folder->AddVector2("Scroll", &mScroll, 0.0f, 100.0f, 0.001f, 0, 0);
    folder->AddVector2("Position", &mPosition, 0.0f, 640.0f, 0.001f, 0, 0);
    folder->AddVector2("Size", &mSize, 1.0f, 640.0f, 0.001f, 0, 0);
    folder->AddVector4("Fade", &mFade, 0.0f, 1.0f, 0.001f, 0, 0);
}

void RenderConfig::Haze::ReadCsv(CsvTab& csv) {
    mEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
    if (mEnabled != 0) {
        const char* cell = csv.GetNextCell();
        do {
            if (strcmp("WARP", cell) == 0) {
                mWarp = atof(csv.GetNextCell());
            } else if (strcmp("SCALE", cell) == 0) {
                mScale.x = atof(csv.GetNextCell());
                mScale.y = atof(csv.GetNextCell());
            } else if (strcmp("SCROLL", cell) == 0) {
                mScroll.x = atof(csv.GetNextCell());
                mScroll.y = atof(csv.GetNextCell());
            } else if (strcmp("POS", cell) == 0) {
                mPosition.x = atof(csv.GetNextCell());
                mPosition.y = atof(csv.GetNextCell());
            } else if (strcmp("SIZE", cell) == 0) {
                mSize.x = atof(csv.GetNextCell());
                mSize.y = atof(csv.GetNextCell());
            } else if (strcmp("FADE", cell) == 0) {
                mFade.x = atof(csv.GetNextCell());
                mFade.y = atof(csv.GetNextCell());
                mFade.z = atof(csv.GetNextCell());
                mFade.w = atof(csv.GetNextCell());
            } else {
                cell = csv.GetNextCell();
            }
        } while (strcmp("", cell) != 0);
    }
}

void RenderConfig::ShadowParam::ReadCsv(CsvTab& csv) {
    if (strcmp(csv.GetNextCell(), "ON") == 0) {
        mEnabled = 1;
        mCullDistance = atof(csv.GetNextCell());
        float r = atof(csv.GetNextCell());
        float g = atof(csv.GetNextCell());
        float b = atof(csv.GetNextCell());
        mColor = Color(r, g, b, 1.0f);
        float x = atof(csv.GetNextCell());
        float y = atof(csv.GetNextCell());
        float z = atof(csv.GetNextCell());
        mDirection = Vector3(x, y, z);
        if (strcmp(csv.GetNextCell(), "ADD") == 0) {
            mMode = 1;
        }
    } else {
        mEnabled = 0;
    }
}

void RenderConfig::ShadowParam::AddParams(MindowsFolder* folder) {
    folder->AddBool("Shadow Enabled", &mEnabled, 0, 0);
    folder->AddVector3("Direction", &mDirection, -1.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("Cull Distance", &mCullDistance, 0.0f, 5000.0f, 10.0f, 0, 0);
    folder->AddColorRGBA("Color", &mColor, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddInt("Mode", &mMode, 0, 1, 1, 0, 0);
}

void RenderConfig::ColorMatrix::ReadCsv(CsvTab& csv) {
    mEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
    mRow[0].x = atof(csv.GetNextCell());
    mRow[0].y = atof(csv.GetNextCell());
    mRow[0].z = atof(csv.GetNextCell());
    mRow[0].w = atof(csv.GetNextCell());
    mRow[1].x = atof(csv.GetNextCell());
    mRow[1].y = atof(csv.GetNextCell());
    mRow[1].z = atof(csv.GetNextCell());
    mRow[1].w = atof(csv.GetNextCell());
    mRow[2].x = atof(csv.GetNextCell());
    mRow[2].y = atof(csv.GetNextCell());
    mRow[2].z = atof(csv.GetNextCell());
    mRow[2].w = atof(csv.GetNextCell());
    mRow[3].x = atof(csv.GetNextCell());
    mRow[3].y = atof(csv.GetNextCell());
    mRow[3].z = atof(csv.GetNextCell());
    mRow[3].w = atof(csv.GetNextCell());
    mMonoEnable = strcmp(csv.GetNextCell(), "ON") == 0;
    if (mMonoEnable != 0) {
        mEnabled = 1;
    }
    mMonoRate = atof(csv.GetNextCell());
    // The last number is read but not used.
    atoi(csv.GetNextCell());
    mPriority = 0;
}

void RenderConfig::ColorMatrix::AddParams(MindowsFolder* folder) {
    folder->AddBool("Enabled", &mEnabled, 0, 0);
    folder->AddInt("Priority", &mPriority, -10, 10, 1, 0, 0);
    folder->AddVector4("Row 0", &mRow[0], 0.0f, 4.0f, 0.01f, 0, 0);
    folder->AddVector4("Row 1", &mRow[1], 0.0f, 4.0f, 0.01f, 0, 0);
    folder->AddVector4("Row 2", &mRow[2], 0.0f, 4.0f, 0.01f, 0, 0);
    folder->AddVector4("Row 3", &mRow[3], -0.5f, 0.5f, 0.01f, 0, 0);
    folder->AddBool("MonoEnable", &mMonoEnable, 0, 0);
    folder->AddFloat("MonoRate", &mMonoRate, 0.0f, 4.0f, 0.01f, 0, 0);
}

void RenderConfig::GammaSettings::AddParams(MindowsFolder* folder) {
    folder->AddBool("Enabled", &mEnabled, 0, 0);
    folder->AddBool("Debug", &mDebug, 0, 0);
    folder->AddFloat("Priority", &mPriority, -10000.0f, 10000.0f, 0.01f, 0, 0);
    folder->AddFloat("LUT Scale", &mLutScale, -10000.0f, 10000.0f, 0.01f, 0, 0);
    folder->AddFloat("Gamma Scale", &mGammaScale, -10000.0f, 10000.0f, 0.01f, 0, 0);
    for (int i = 0; i < 8; i++) {
        char name[256];
        sprintf(name, "Gamma %d", i);
        folder->AddFloat(name, &mGamma[i], -10.0f, 10.0f, 0.01f, 0, 0);
    }
}

RenderConfig::GammaSettings::GammaSettings()
    : mDebug(0), mEnabled(0), mPriority(0.0f), mLutScale(0.08f), mGammaScale(1.0f) {
    for (int i = 0; i < 8; i++) {
        mGamma[i] = 1.0f;
    }
}

void RenderConfig::GammaSettings::ReadCsv(CsvTab& csv) {
    mEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
    if (mEnabled != 0) {
        const char* cell = csv.GetNextCell();
        do {
            if (strcmp("LUT", cell) == 0) {
                mLutScale = atof(csv.GetNextCell());
            } else if (strcmp("PRIORITY", cell) == 0) {
                mPriority = atof(csv.GetNextCell());
            } else if (strcmp("GAMMA", cell) == 0) {
                for (int i = 0; i < 8; i++) {
                    mGamma[i] = atof(csv.GetNextCell());
                }
            } else {
                cell = csv.GetNextCell();
            }
        } while (strcmp("", cell) != 0);
    }
}

}  // namespace atn
