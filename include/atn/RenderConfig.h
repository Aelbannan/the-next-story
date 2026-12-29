#pragma once
#ifndef ATN_RENDERCONFIG_H
#define ATN_RENDERCONFIG_H

#include "atn/Color.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"

namespace atn {

class CsvTab;
class MindowsFolder;

// Fog of a scene, sizeof 0x1C. The name is in LastWorld_tools.rso.
struct FogSettings {
    // Values of mMode. Names after the GX_FOG_ types that they select.
    enum { MODE_NONE = 0, MODE_LIN = 1, MODE_EXP = 2, MODE_EXP2 = 3, MODE_REVEXP = 4, MODE_REVEXP2 = 5 };
    // inlined at 0x800BC8FC
    FogSettings() : mMode(MODE_NONE), mStart(150.0f), mEnd(500.0f), mColor(0.5f, 0.5f, 0.5f, 1.0f) {}

    int mMode;     // +0x00: MODE_
    float mStart;  // +0x04
    float mEnd;    // +0x08
    Color mColor;  // +0x0C
};

// Settings of the "Render" debug folder, sizeof 0x424 (0x800B95C4), constructor 0x800B9618.
// The names of the nested types and of the Set functions are in LastWorld_tools.rso; which function belongs to which
// type follows from the words of the map file (0x8049F4F4). The members have the names of the debug folder.
// Member names without a source in their comment are descriptive.
class RenderConfig {
public:
    // Constructor inlined in LastCocoonEgg::ScreenEffect::ScreenEffect and MapTask::ReadMapFile. sizeof 0x80. The
    // members have the names of the "Bloom" debug folder (0x800B9618).
    struct Bloom {
        Bloom()
            : mEnabled(1), mDebug(0), mSize(3), mDarkSteps(3), mStrength(1), mStrengthScale(1.0f), mBlurWidth(1.25f),
              mBlurHeight(1.25f), mBlurAngle(0.0f) {
            mKernel[0] = 2.0f;
            mKernel[1] = 1.0f;
            mKernel[3] = 1.0f;
            mKernel[2] = 0.5f;
            mKernel[4] = 0.5f;
            mColor[0] = Color(1.0f, 1.0f, 1.0f, 1.0f);
            mColor[1] = Color(1.0f, 1.0f, 1.0f, 1.0f);
            mColor[2] = Color(1.0f, 1.0f, 1.0f, 1.0f);
            mBias[0] = 0;
            mBias[1] = 0;
            mBias[2] = 0;
            mScale[0] = 0;
            mScale[1] = 0;
            mScale[2] = 0;
        }

        // Inlined in PostFxBloom::Render, the names are descriptive.
        const float* GetKernel() const { return mKernel; }
        float GetBlurWidth() const { return mBlurWidth; }
        float GetBlurHeight() const { return mBlurHeight; }

        int mEnabled;     // +0x00
        int mDebug;       // +0x04
        int mSize;       // +0x08
        int mDarkSteps;       // +0x0C
        int mStrength;       // +0x10
        float mStrengthScale;     // +0x14
        float mBlurWidth;     // +0x18
        float mBlurHeight;     // +0x1C
        float mBlurAngle;     // +0x20
        float mKernel[5];  // +0x24
        Color mColor[3];  // +0x38
        int mBias[3];    // +0x68
        int mScale[3];    // +0x74
    };

    // Depth of field, sizeof 0x30.
    struct Dof {
        Dof()
            : mEnabled(1), mDebug(0), mView(0), mClearFar(1), mStart(200.0f), mEnd(500.0f), mNearStart(30.0f),
              mNearEnd(10.0f), mWidth(320), mHeight(224), mBlurWidth(1.5f), mBlurHeight(1.5f) {}

        int mEnabled;   // +0x00
        int mDebug;     // +0x04
        int mView;      // +0x08
        int mClearFar;  // +0x0C: word CLEARFAR, the greatest depth is not blurred
        float mStart;   // +0x10
        float mEnd;     // +0x14
        float mNearStart;  // +0x18
        float mNearEnd;  // +0x1C
        int mWidth;     // +0x20
        int mHeight;    // +0x24
        float mBlurWidth;  // +0x28
        float mBlurHeight;  // +0x2C
    };

    // sizeof 0x28.
    struct ShadowParam {
        ShadowParam()
            : mEnabled(1), mMode(0), mCullDistance(250.0f), mColor(0.5f, 0.5f, 0.5f, 1.0f) {
            SetDirection(Vector3(1.0f, -1.0f, 1.0f).GetNormalize());
        }

        void SetDirection(const Vector3& direction) { mDirection = direction; }  // the name is descriptive

        void ReadCsv(CsvTab& csv);  // 0x800BBD90, name descriptive: reads the values from the map file
        void AddParams(MindowsFolder* folder);  // 0x800BBEFC, the name is descriptive

        int mEnabled;        // +0x00
        int mMode;           // +0x04
        float mCullDistance;  // +0x08
        Color mColor;        // +0x0C
        Vector3 mDirection;  // +0x1C
    };

    // sizeof 0x48.
    struct GodRay {
        // Values of mMode. Names from the texts of the map files.
        enum { MODE_POINT = 0, MODE_DIRECTION = 1, MODE_CAMERA = 2 };
        GodRay()
            : mEnabled(0), mDebug(0), mSizeShift(2), mIterations(3), mDirectional(1), mUseColor(0), mMode(MODE_POINT),
              mBlurWidth(-3.0f),
              mBlurHeight(-3.0f), mRadialScale(1.0f), mColor(0.75f, 0.75f, 0.75f, 1.0f), mPosition(0.0f, 1.0f, 0.0f),
              mRadius(100.0f) {
        }

        // 0x800BB4FC: adds the values to a debug folder, the name is descriptive
        void AddParams(MindowsFolder* folder);
        void ReadCsv(CsvTab& csv);  // 0x800BB6C0, name descriptive: reads the values from the map file

        int mEnabled;    // +0x00
        int mDebug;      // +0x04
        int mSizeShift;  // +0x08
        int mIterations;  // +0x0C
        int mDirectional;  // +0x10: 0 or 1, the meaning of mPosition
        int mUseColor;   // +0x14
        int mMode;       // +0x18: MODE_
        float mBlurWidth;  // +0x1C
        float mBlurHeight;  // +0x20
        float mRadialScale;  // +0x24
        Color mColor;    // +0x28
        Vector3 mPosition;  // +0x38
        float mRadius;   // +0x44
    };

    // sizeof 0x50.
    struct ColorMatrix {
        ColorMatrix() : mEnabled(0), mPriority(0), mMonoEnable(0), mMonoRate(1.0f) {
            mRow[0] = Vector4(1.0f, 0.0f, 0.0f, 0.0f);
            mRow[1] = Vector4(0.0f, 1.0f, 0.0f, 0.0f);
            mRow[2] = Vector4(0.0f, 0.0f, 1.0f, 0.0f);
            mRow[3] = Vector4(0.0f, 0.0f, 0.0f, 0.0f);
        }

        void ReadCsv(CsvTab& csv);  // 0x800BBFE8, name descriptive: reads the values from the map file
        void AddParams(MindowsFolder* folder);  // 0x800BC194, the name is descriptive

        int mEnabled;     // +0x00
        Vector4 mRow[4];  // +0x04
        int mPriority;    // +0x44
        int mMonoEnable;  // +0x48
        float mMonoRate;  // +0x4C
    };

    // sizeof 0x34, from the members that the constructor sets.
    struct GammaSettings {
        GammaSettings();  // 0x800BC2E0

        // only inlined, in the constructor of RenderConfig; the name is descriptive
        void AddParams(MindowsFolder* folder);

        void ReadCsv(CsvTab& csv);  // 0x800BC328, name descriptive: reads the values from the map file

        int mDebug;        // +0x00
        int mEnabled;      // +0x04
        float mPriority;   // +0x08
        float mGamma[8];   // +0x0C
        float mLutScale;   // +0x2C
        float mGammaScale;  // +0x30
    };

    // Debug folder "Damage"; the type name is in LastWorld_tools.rso. Effect that database/camp/camp_config.csv
    // describes (0x805303D4), sizeof 0x24, copy constructor 0x80366E08.
    // The last members have the names of the words of that file.
    struct DamageEffect {
        // 0x803D6E3C
        DamageEffect()
            : mEnabled(0), mDebug(0), mColor(1.0f, 1.0f, 1.0f, 1.0f), mAngle(0.0f), mScale(0.0f), mZoom(0.0f) {}

        int mEnabled;  // +0x00
        int mDebug;    // +0x04
        Color mColor;  // +0x08
        float mAngle;  // +0x18
        float mScale;  // +0x1C
        float mZoom;   // +0x20
    };

    // Debug folder "Rain".
    struct Rain {
        Rain() : mEnabled(0), mDebug(0), mWarp(1.0f), mRate(0.05f) {}

        void AddParams(MindowsFolder* folder);  // 0x800BB8D8, the name is descriptive
        void ReadCsv(CsvTab& csv);              // 0x800BB994, name descriptive: reads the values from the map file

        int mEnabled;  // +0x00: Enabled
        int mDebug;    // +0x04: Debug
        float mWarp;   // +0x08: Warp
        float mRate;   // +0x0C: Rate
    };

    // Debug folder "Haze", sizeof 0x3C.
    struct Haze {
        Haze()
            : mEnabled(0), mDebug(0), mWarp(0.2f), mScroll(0.0f, 0.01f), mScale(10.0f, 5.0f), mPosition(0.0f, 224.0f),
              mSize(640.0f, 224.0f), mFade(0.0f, 0.0f, 1.0f, 1.0f) {}

        void AddParams(MindowsFolder* folder);  // 0x800BBA64, the name is descriptive
        void ReadCsv(CsvTab& csv);              // 0x800BBBB0, name descriptive: reads the values from the map file

        int mEnabled;       // +0x00
        int mDebug;         // +0x04
        float mWarp;        // +0x08
        Vector2 mScroll;    // +0x0C
        Vector2 mScale;     // +0x14
        Vector2 mPosition;  // +0x1C
        Vector2 mSize;      // +0x24
        Vector4 mFade;      // +0x2C: how strong the effect is at the four corners
    };

    // Settings of the motion blur, debug folder "MotionBlur". The type name is in LastWorld_tools.rso.
    struct MBlur {
        MBlur()
            : mEnabled(0), mDebug(0), mFrozen(0), mScale(1.0f), mShift(0.0f), mStartBlend(0), mEndBlend(0),
              mStartBlendSpeed(0.02f),
              mEndBlendSpeed(0.02f) {}

        int mEnabled;  // +0x00, enables the effect
        int mDebug;    // +0x04
        int mFrozen;   // +0x08
        float mScale;  // +0x0C
        float mShift;  // +0x10
        int mStartBlend;  // +0x14
        int mEndBlend;  // +0x18
        float mStartBlendSpeed;  // +0x1C
        float mEndBlendSpeed;  // +0x20
    };

    // Fog, sizeof 0x1C. The name is in LastWorld_tools.rso, whose debug symbols have it between DebugParam and
    // DamageEffect; the size of its record is that of the same four members as FogSettings.
    struct Fog {
        Fog() : mMode(0), mStart(0.0f), mEnd(500.0f), mColor(0.6f, 0.6f, 0.5f, 1.0f) {}

        int mMode;     // +0x00
        float mStart;  // +0x04
        float mEnd;    // +0x08
        Color mColor;  // +0x0C
    };

    // Switches of the debug folder "Debug". The name of the type is in LastWorld_tools.rso; its extent follows from the
    // folder and from the constructor, whose instruction order needs a constructor of its own here.
    struct DebugParam {
        DebugParam()
            : mDrawLight(0), mUnuseModelFrustum(0), mDrawModelBone(0), mDrawModelBounding(0), mModelDrawOff(0),
              mDrawSafeArea(0), mDraw43Area(0),
              mWireframe(0), mUnk024(0), mDisableLightMap(0), mDisableFog(0), mDispCopyGamma(0), mGamma(10),
              mScreenShot(0) {}

        int mDrawLight;                // +0x004 "DrawLight", calls LightList::DrawDebug every frame (0x800BE530)
        int mUnuseModelFrustum;        // +0x008
        int mDrawModelBone;            // +0x00C "DrawModelBone", draws the nodes of the models (0x8008CD60)
        int mDrawModelBounding;        // +0x010 "DrawModelBounding", draws the bounding spheres of the models
        int mModelDrawOff;             // +0x014 "ModelDrawOff", draws only occluders
        int mDrawSafeArea;             // +0x018 "DrawSafeArea", draws the safe areas of a television (0x800BE120)
        int mDraw43Area;               // +0x01C "Draw4:3Area", draws the borders of a 4:3 picture on a wide screen
                                       // (0x800BE090)
        int mWireframe;                // +0x020
        int mUnk024;                   // +0x024, only set by the constructor
        int mDisableLightMap;          // +0x028
        int mDisableFog;               // +0x02C "Disable Fog", turns all fog off (RenderManager::SetFog)
        int mDispCopyGamma;            // +0x030 "Gamma"
        int mGamma;                    // +0x034 "Gamma" (1 to 30), raised during some movies (0x8048E9E0)
        int mScreenShot;               // +0x038
    };

    static RenderConfig* instance_;  // 0x8087EFA8

    static void Create();  // 0x800B95C4; the name is descriptive
    RenderConfig();        // 0x800B9618

    // Inline; large functions call the weak copies at 0x802F0990 and 0x802F0988. The names are descriptive.
    static RenderConfig* Order() { return instance_; }  // name in LastWorld_tools.rso, assigned by elimination
    float GetFrameStep() const { return mFrameSpeed; }
    // Inlined in MapPartsArea::Execute, the name is descriptive.
    Vector2 GetCloudSpeed() const { return Vector2(mCloudSpeedX, mCloudSpeedY); }

    void SetClearColor(const Color& color) { mClearColor = color; }
    void SetBloom(const Bloom& bloom) { mBloom = bloom; }
    void SetDof(const Dof& dof) { mDof = dof; }
    void SetShadowParams(const ShadowParam& param) { mShadow = param; }
    void SetGodRay(const GodRay& godRay) { mGodRay = godRay; }
    void SetColorMatrix(const ColorMatrix& matrix) { mColorMatrix = matrix; }  // 0x80366D40
    const Bloom& GetBloom() const { return mBloom; }  // 0x80453DB4, name in LastWorld_tools.rso
    // Inlined in NewTitleTask::Query, where the order of the instructions shows them; the names
    // are in LastWorld_tools.rso.
    const Color& GetClearColor() const { return mClearColor; }
    const Dof& GetDof() const { return mDof; }
    // Weak functions of NewCampTask.cpp; the names are descriptive.
    GammaSettings& GetGamma() { return mGamma; }               // 0x8052B7F4
    void SetGamma(const GammaSettings& gamma) { mGamma = gamma; }
    // These two put effects back to their default values. Two functions, because the game loads instance_ once for
    // each and keeps the temporaries apart (0x8049ED90). The names are descriptive.
    void ResetEffects() {
        mBloom.mEnabled = 1;
        SetBloom(Bloom());
        mDof.mEnabled = 1;
        SetDof(Dof());
        SetGodRay(GodRay());
        SetColorMatrix(ColorMatrix());
    }
    void ResetShadow() { SetShadowParams(ShadowParam()); }
    // Inlined in atn/Layer2DBlur.cpp (0x800B2EA0), the names of the last two are descriptive.
    GodRay& GetGodRay() { return mGodRay; }  // not const: symbol in LastWorld_tools.rso
    float Get2DBlurWidth() const { return m2DBlurWidth; }
    float Get2DBlurHeight() const { return m2DBlurHeight; }
    void SetCameraNearClip(float clip) { mCameraNearClip = clip; }
    void SetCameraFarClip(float clip) { mCameraFarClip = clip; }

    // Weak functions in the game, emitted in GameTask.cpp. The names are descriptive.
    const DamageEffect& GetDamage() const { return mDamage; }            // 0x80366DA4
    void SetDamage(DamageEffect param) { mDamage = param; }              // 0x80366DAC
    void SetMotionBlurEnabled(int enable) { mMotionBlur.mEnabled = enable; }  // 0x80366DF8, name descriptive
    void SetFrameStep(float frameStep) { mFrameSpeed = frameStep; }  // 0x80366E00, name descriptive
    ColorMatrix& GetColorMatrix() { return mColorMatrix; }  // 0x80373100, name in LastWorld_tools.rso
    MBlur& GetMotionBlur() { return mMotionBlur; }
    void SetMotionBlur(const MBlur& param) { mMotionBlur = param; }

    MindowsScopePtr mMindows;      // +0x000, owns mFolder
    DebugParam mDebugParam;  // +0x004
    // Size of the shadow map. Inlined in LayerShadow::Begin and End; the names are descriptive.
    int GetMapWidth() const { return mMapWidth; }
    int GetMapHeight() const { return mMapHeight; }
    // Corners of the shadow volume. Inlined in LayerShadow::Prepare; the names are descriptive.
    float GetMinX() const { return mMinX; }
    float GetMinY() const { return mMinY; }
    float GetMinZ() const { return mMinZ; }
    float GetMaxX() const { return mMaxX; }
    float GetMaxY() const { return mMaxY; }
    ShadowParam& GetShadowParams() { return mShadow; }  // inlined, name in LastWorld_tools.rso, reference inferred
    float GetMaxZ() const { return mMaxZ; }
    // Inlined in Event::Manager::StartMovie; the names are descriptive.
    int GetGammaValue() const { return mDebugParam.mGamma; }
    void SetGammaValue(int value) { mDebugParam.mGamma = value; }

    Color mClearColor;             // +0x03C
    MindowsFolder* mFolder;        // +0x04C, the "Render" debug folder; RenderManager adds to it (0x800BD104)
    int mSimpleShaders;            // +0x050 "Simple Shaders": the shaders "default" and "color" (0x80081080)
    Bloom mBloom;                  // +0x054
    Dof mDof;                      // +0x0D4
    ShadowParam mShadow;           // +0x104
    // Debug folder "Shadow".
    int mShadowDebug;              // +0x12C
    int mUseDepthMap;              // +0x130
    int mNoDepth;                  // +0x134 "No Depth", set for some maps (MapTask::IsNoDepthMap)
    int mCasterAabb;               // +0x138
    int mSelfShadow;               // +0x13C
    int mGenerateFrustum;          // +0x140
    int mEnableCoverage;           // +0x144 "Enable Coverage", the script switches it off in one scene (0x803A0D70)
    int mForceCoverage;            // +0x148
    int mDebugCoverage;            // +0x14C
    int mCullShadowShaders;        // +0x150
    int mBias;                     // +0x154 "Bias", added to the depth ramp of the RenderManager (0x800BD9C0)
    int mMapWidth;                 // +0x158
    int mMapHeight;                // +0x15C
    float mMaxZ;                   // +0x160
    float mMinZ;                   // +0x164
    float mMaxY;                   // +0x168
    float mMinY;                   // +0x16C
    float mMaxX;                   // +0x170
    float mMinX;                   // +0x174
    int mLodBias;                  // +0x178 "Lod Bias", added to the level of detail in the shadow (ModelBase::Render)
    int mShadowClamp;              // +0x17C
    float mClamp;                  // +0x180
    int mForceDepth;               // +0x184
    int mForceProject;             // +0x188
    int mSimpleProject;            // +0x18C
    float mAabbBias;               // +0x190
    Fog mFog;                      // +0x194, only set by the constructor
    // Debug folder "LOD", more at +0x20C.
    float mShaderDist;             // +0x1B0
    int mShaderBias;               // +0x1B4
    float mNodeArea;               // +0x1B8
    int mNodeDebug;                // +0x1BC
    float mCameraNearClip;         // +0x1C0, word CAMERA_CLIP
    float mCameraFarClip;          // +0x1C4
    int mShowGpuInfo;              // +0x1C8
    int mGpuInfoDepth;             // +0x1CC
    // Debug folder "Occlusion".
    int mOcclusionEnabled;         // +0x1D0 "Enabled", if set, atn::ModelInstance tests its bounding box
    int mOcclusionAabb;            // +0x1D4
    float mOcclusionZBias;         // +0x1D8
    int mOcclusionDebug;           // +0x1DC
    int mOcclusionDebugModel;      // +0x1E0
    int mOcclusionDebug3D;         // +0x1E4
    int mUnk1E8;                   // +0x1E8, only set by the constructor
    float mOcclusionCullDist;      // +0x1EC "Cull Dist": distance up to which occluders are used (0x8008D78C)
    float mOcclusionCullArea;      // +0x1F0 "Cull Area": width and height of the smallest occluder on the screen
    float mOcclusionModelArea;     // +0x1F4
    Vector3 mOcclusionScale;       // +0x1F8
    int mDeltaShader;              // +0x204
    int mForceLightingOff;         // +0x208
    float mLodDistance[3];         // +0x20C: from this distance the levels of detail 1 to 3 are used (0x80092A4C)
    float mNoMotion;               // +0x218 "No Motion", distance from which CharaTask::Update leaves the motion out
    float mHalfMotion;             // +0x21C "Half Motion", distance from which
                                   // CharaTask::ControlMotion plays only one motion
    int mHalfRate;                 // +0x220 "Half Rate", beyond mHalfMotion only one of so many frames is calculated
                                   // (0x80145334)
    int mTexAnisotropy;            // +0x224, for textures with mipmaps (0x8007B100); the names are descriptive
    int mTexEdgeFilter;            // +0x228
    float mTexMipBias;             // +0x22C
    int mForceNoMips;              // +0x230
    int mShowMips;                 // +0x234
    float mBloomDepth;             // +0x238
    float mDofDepth;               // +0x23C, depth of the depth of field
    MBlur mMotionBlur;             // +0x240
    GodRay mGodRay;                // +0x264
    Rain mRain;                    // +0x2AC
    Haze mHaze;                    // +0x2BC
    // Debug folder "Weather".
    int mCloudsEnabled;            // +0x2F8
    float mCloudSize;              // +0x2FC
    float mCloudSpeedX;            // +0x300
    float mCloudSpeedY;            // +0x304
    int mViewReflection;           // +0x308
    int mUnk30C;                   // +0x30C, only set by the constructor
    int mUnk310;                   // +0x310, only set by the constructor
    int mUnk314;                   // +0x314, 320, only set by the constructor
    int mUnk318;                   // +0x318, 224, only set by the constructor
    int mViewMask;                 // +0x31C
    int mViewMaskFull;             // +0x320
    ColorMatrix mColorMatrix;      // +0x324
    DamageEffect mDamage;          // +0x374, debug folder "Damage"
    int mDeferred;                 // +0x398 "Deferred", set for all maps but the towns and dungeon 18-1 (0x8049ED90)
    int mDeferredSort;             // +0x39C "DeferredSort", sorts the elements of a layer by material (0x800BE8B4)
    int mMaterialDelta;            // +0x3A0
    float mFrameSpeed;             // +0x3A4 "FrameSpeed", 1 at normal speed
    // Values of mCacheMode: the texture cache that GraphicsDevice::SetDefaultState sets. Names descriptive, after the
    // classes TextureCacheManager8x32 and TextureCacheManager4x128.
    enum { CACHE_MODE_GX = 0, CACHE_MODE_8X32 = 1, CACHE_MODE_4X128 = 2 };
    int mCacheMode;                // +0x3A8, "CacheMode", CACHE_MODE_
    int mFilter;                   // +0x3AC "Filter", 0 for a progressive picture (0x800BC798), saved and restored
                                   // around a movie (0x8048E9E0)
    int mVerticalFilter[7];        // +0x3B0, the name is descriptive
    int mVerticalFilterSum;        // +0x3CC
    int mUnk3D0;                   // +0x3D0, only set by the constructor
    int mUnk3D4;                   // +0x3D4, only set by the constructor
    float mUnk3D8;                 // +0x3D8, only set by the constructor
    GammaSettings mGamma;          // +0x3DC
    int mShadowLod;                // +0x410 "Shadow LOD", enables mUseShadowLod of the characters (CharaTask::Update)
    int mFps15;                    // +0x414 "Fps15"
    // Debug folder "2DBlur".
    float m2DBlurWidth;            // +0x418
    float m2DBlurHeight;           // +0x41C
    float m2DBlurAngle;            // +0x420
};

}  // namespace atn

#endif  // ATN_RENDERCONFIG_H
