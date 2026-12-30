#include "atn/RenderManager.h"

#include "MemoryTag.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRender.h"
#include "atn/IRenderLayer.h"
#include "atn/Layer3D.h"
#include "atn/Layer2D.h"
#include "atn/LayerPrerender.h"
#include "atn/LayerZPrePass.h"
#include "atn/Layer2D3D.h"
#include "atn/Layer2DBlur.h"
#include "atn/LayerOcclusionCPU.h"
#include "atn/LayerPost3D.h"
#include "atn/LayerPostFx.h"
#include "atn/LayerReflect.h"
#include "atn/LayerShadow.h"
#include "atn/Light.h"
#include "atn/LightList.h"
#include "atn/Material.h"
#include "atn/MathUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/MemoryManager.h"
#include "atn/ModelDraw.h"
#include "atn/MindowsFolder.h"
#include "atn/PictureEffects.h"
#include "atn/PictureMotion.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderLists.h"
#include "atn/Scene.h"
#include "atn/ShaderManager.h"
#include "atn/SimpleVector.h"
#include "atn/TextureMatrix.h"
#include "tns/draw_distance.hpp"
#include "tns/endian.hpp"
#include "tns/frame_rate.hpp"
#include "tns/widescreen.hpp"

#include <algorithm>
#include <revolution/GX.h>
#include <revolution/MTX.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/VI.h>
#include <string.h>
#include <utility>

unsigned char gIsDepthOnly;  // set while the shadow or the depth only pass is drawn

namespace atn {

RenderManager* RenderManager::instance_;
Scene* RenderManager::sMainScene;

void DeferredMeshCommand::CalcKey() {
    // Only sorts equal materials together: two that differ in the upper bits of the address may share a key.
    mKey = (((unsigned int)(uintptr_t)mMaterial << 2) & 0x1FFFFFC0) | (mFlags & 0x3F);
    if (mMaterial != 0) {
        mKey |= mMaterial->mSortPriority << 28;
    }
}

void RenderManager::CreateRampTexture(GXTexObj* texture) {
    u32 size = GXGetTexBufferSize(256, 1, GX_TF_I8, GX_FALSE, 0);
    unsigned char* buffer = mRampBuffer == 0
                                ? MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0)
                                : mRampBuffer;
    for (int i = 0; i < 256; i++) {
        int block = (i >> 3) * 32;
        int x = i & 7;
        int value = (i - 128) * 4;
        value = Clamp(value, 0, 255);
        buffer[block + x] = value;
        buffer[block + x + 8] = value;
        buffer[block + x + 16] = value;
        buffer[block + x + 24] = value;
    }
    GXInitTexObj(texture, buffer, 256, 1, GX_TF_I8, GX_CLAMP, GX_REPEAT, GX_FALSE);
    GXInitTexObjLOD(texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    DCFlushRange(buffer, size);
}

void RenderManager::CreateDepthRamp(GXTexObj* texture, int bias) {
    unsigned short* buffer;
    u32 size = GXGetTexBufferSize(256, 256, GX_TF_IA8, GX_FALSE, 0);
    buffer = mDepthRampBuffer;
    if (buffer == 0) {
        buffer = (unsigned short*)MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    }
    for (int i = 0; i < 0x10000; i++) {
        int depth = i + bias;
        if (depth < 0) {
            depth = 0;
        }
        if (depth > 0xFFFF) {
            depth = 0xFFFF;
        }
        // The high byte is the column and the low byte the row, in blocks of 4 x 4 pixels.
        int x = (depth & 0xFF00) >> 8;
        int y = depth & 0xFF;
        // Alpha is the high byte and comes first in the texture on every machine.
        tns::BE<u16> texel;
        texel = static_cast<u16>(i);
        memcpy(&buffer[((y & 3) << 2) + ((y >> 2) << 10) + (((x >> 2) << 4) + (x & 3))], &texel, sizeof(texel));
    }
    GXInitTexObj(texture, buffer, 256, 256, GX_TF_IA8, GX_CLAMP, GX_REPEAT, GX_FALSE);
    GXInitTexObjLOD(texture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    DCFlushRange(buffer, size);
    mDepthRampBuffer = buffer;
}

void RenderManager::CreateInstance() {
    RenderConfig::Create();
    if (SCGetProgressiveMode() == 1 && VIGetDTVStatus() == 1) {
        RenderConfig::instance_->mVerticalFilter[0] = 6;
        RenderConfig::instance_->mVerticalFilter[1] = 8;
        RenderConfig::instance_->mVerticalFilter[2] = 10;
        RenderConfig::instance_->mVerticalFilter[3] = 16;
        RenderConfig::instance_->mVerticalFilter[4] = 10;
        RenderConfig::instance_->mVerticalFilter[5] = 8;
        RenderConfig::instance_->mVerticalFilter[6] = 6;
        RenderConfig::instance_->mFilter = 0;
    } else {
        RenderConfig::instance_->mFilter = 1;
    }
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_6, "", "", 0) RenderManager;
    }
}

RenderManager::RenderManager()
    : mUnk0FC(0.0f, 0.0f), mLayerNo(-1), mSceneCallbackParam(0),
      mDepthRampBuffer(0), mRampBuffer(0), mUseReflectionCamera(0), mIsFogSet(0) {
    mIsSplit = mIsSecondPicture = false;
    mOwnViews = VIEW_NONE;
    mReflectionEnabled = 0;
    mUseCameraPosition = 0;
    memset(mLists, 0, sizeof(mLists));
    memset(mListSizes, 0, sizeof(mListSizes));
    memset(mLayers, 0, sizeof(mLayers));

    sMainScene = new (MEMORY_TAG_6, "", "", 0) Scene;
    mScene = sMainScene;
    Light light;
    light.SetDirectional(Vector3(-2.0f, -3.0f, 4.0f).GetNormalize(), Color(1.0f, 1.0f, 1.0f, 1.0f));
    mScene->AddLight(light);

    mScene->AddReflectMindows(RenderConfig::instance_->mFolder->AddFolder("Reflection"));
    MindowsFolder* folder = RenderConfig::instance_->mFolder->AddFolder("Fog");
    folder->AddInt("Fog Mode", &mScene->GetFog().mMode, 0, 6, 1, 0, 0);
    folder->AddFloat("Fog Start", &mScene->GetFog().mStart, 0.0f, 10000.0f, 1.0f, 0, 0);
    folder->AddFloat("Fog End", &mScene->GetFog().mEnd, 0.0f, 10000.0f, 1.0f, 0, 0);
    folder->AddFloat("Fog R", &mScene->GetFog().mColor.r, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("Fog G", &mScene->GetFog().mColor.g, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("Fog B", &mScene->GetFog().mColor.b, 0.0f, 1.0f, 0.01f, 0, 0);
    folder = RenderConfig::instance_->mFolder->AddFolder("KeyLight");
    mScene->GetLight(0)->AddMindows(folder);
    folder = RenderConfig::instance_->mFolder->AddFolder("Ambient");
    folder->AddFloat("Ambient R", &mScene->GetAmbientLight().r, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("Ambient G", &mScene->GetAmbientLight().g, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("Ambient B", &mScene->GetAmbientLight().b, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("LS R", &mScene->GetLightSurround().r, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("LS G", &mScene->GetLightSurround().g, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("LS B", &mScene->GetLightSurround().b, 0.0f, 1.0f, 0.01f, 0, 0);

    mLayers[LAYER_PRERENDER] = new (MEMORY_TAG_6, "", "", 0) LayerPrerender;
    mLayers[LAYER_SHADOW] = new (MEMORY_TAG_6, "", "", 0) LayerShadow;
    mLayers[LAYER_OCCLUSION_CPU] = new (MEMORY_TAG_6, "", "", 0) LayerOcclusionCPU;
    mLayers[LAYER_REFLECT] = new (MEMORY_TAG_6, "", "", 0) LayerReflect;
    mLayers[LAYER_OUTLINE_COLOR] = 0;
    mLayers[LAYER_COMPOSITE] = new (MEMORY_TAG_6, "", "", 0) Layer2D("Composite");
    mLayers[LAYER_3D_OUTLINE] = new (MEMORY_TAG_6, "", "", 0) Layer3D("3D Outline", -1, 1, 0);
    mLayers[LAYER_3D_OBJECT] = new (MEMORY_TAG_6, "", "", 0) Layer3D("3D Object", 9, -1, 1);
    mLayers[LAYER_Z_PRE_PASS] = new (MEMORY_TAG_6, "", "", 0) LayerZPrePass;
    mLayers[LAYER_3D_ALPHA] = new (MEMORY_TAG_6, "", "", 0) Layer3D("3D Alpha", 10, -1, 0);
    mLayers[LAYER_POST_3D] = new (MEMORY_TAG_6, "", "", 0) LayerPost3D;
    mLayers[LAYER_EFFECT] = new (MEMORY_TAG_6, "", "", 0) Layer3D("Effect", -1, -1, 0);
    mLayers[LAYER_2D_EFFECT] = new (MEMORY_TAG_6, "", "", 0) Layer2D("2D Effect");
    mLayers[LAYER_3D_DEBUG] = new (MEMORY_TAG_6, "", "", 0) Layer3D("3D Debug", -1, -1, 0);
    mLayers[LAYER_POST_FX] = new (MEMORY_TAG_6, "", "", 0) LayerPostFx;
    mLayers[LAYER_2D_BLUR] = new (MEMORY_TAG_6, "", "", 0) Layer2DBlur;
    mLayers[LAYER_2D_OBJECT] = new (MEMORY_TAG_6, "", "", 0) Layer2D("2D Object");
    mLayers[LAYER_2D_3D] = new (MEMORY_TAG_6, "", "", 0) Layer2D3D;
    mLayers[LAYER_POST_FX_OVER_2D] = new (MEMORY_TAG_6, "", "", 0) LayerPostFx;
    mLayers[LAYER_DEBUG] = new (MEMORY_TAG_6, "", "", 0) Layer2D("Debug");

    folder = RenderConfig::instance_->mFolder->AddFolder("Layers");
    for (int i = 0; i < LAYER_NUM; i++) {
        if (mLayers[i] != 0) {
            mLayers[i]->AddMindows(folder);
        }
    }
}

void RenderManager::Create(int commandSize, const std::string&) {
    mCommands.Create(commandSize);
    ShaderManager::CreateInstance();
    LightList::CreateInstance();
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    u32 size = GXGetTexBufferSize(width, height, GX_TF_Z16, GX_FALSE, 0);
    mDepthBuffer = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    mFrameBuffer.Create(width, height, GX_TF_RGBA8, 1, "FrameBuffer");
    GXInitTexObjLOD(mFrameBuffer.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    CreateRampTexture(&mRampTexObj);
    CreateDepthRamp(&mDepthRamp, RenderConfig::instance_->mBias);
    GXInitTexObj(&mDepthTexture, mDepthBuffer, width, height, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mDepthTexture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

void RenderManager::SetScene(Scene* scene) {
    mScene = scene;
    if (mScene == 0) {
        mScene = sMainScene;
    }
}

void RenderManager::AddRender(IRender* render, int layer, float depth) {
    if (mLayers[layer] == 0) {
        return;
    }
    const int views = GetNewViews(layer);
    if (views == VIEW_NONE) {
        return;
    }
    RenderCommand* command = (RenderCommand*)mCommands.Alloc(sizeof(RenderCommand));
    if (command != 0) {
        command->mRender = render;
        command->mDepth = depth;
        command->mViews = views;
        command->mNext = 0;
        command->mNext = mLists[layer];
        mLists[layer] = command;
        mListSizes[layer]++;
    }
}

int RenderManager::GetNewViews(int layer) const {
    if (!mIsSplit) {
        return VIEW_BOTH;
    }
    if (mOwnViews != VIEW_NONE) {
        return mOwnViews;
    }
    switch (layer) {
    case LAYER_2D_BLUR:
    case LAYER_2D_3D:
    case LAYER_2D_OBJECT:
    case LAYER_DEBUG:
        return VIEW_FIRST;  // most of it has been placed with the camera of the first player
    default:
        return VIEW_BOTH;
    }
}

void RenderManager::KeepView(int view) {
    for (int i = 0; i < LAYER_NUM; i++) {
        if (i == LAYER_COMPOSITE) {
            continue;  // textures for the others, drawn once
        }
        for (RenderCommand** link = &mLists[i]; *link != 0;) {
            if (((*link)->mViews & view) == 0) {
                *link = (*link)->mNext;
                mListSizes[i]--;
            } else {
                link = &(*link)->mNext;
            }
        }
    }
}

void RenderManager::SwapCameras() {
    std::swap(mCamera, mOtherCamera);
    std::swap(mDrawCamera, mOtherDrawCamera);
}

void RenderManager::StartSplit(const Camera& other) {
    mIsSplit = true;
    SetOtherCamera(other);
}

void RenderManager::EndSplit() {
    if (mIsSplit) {
        KeepView(VIEW_FIRST);
        mIsSplit = false;
    }
}

// Order of the objects of a layer: the depth first, the address for equal depths.
struct CompareDepth {
    bool operator()(const RenderCommand* a, const RenderCommand* b) const {
        return a->mDepth > b->mDepth || (a->mDepth == b->mDepth && a < b);
    }
};

// Rectangle in the middle of the screen; the sizes are parts of the size of the screen. Inlined twice in 0x800BDBC8;
// its own copy is removed by the linker. It is not static, because its 640 and 448 come before the 514 of that function
// (0x808810B0).
void DrawSafeArea(float sizeX, float sizeY, unsigned int color) {
    float rateX = (1.0f - sizeX) * 0.5f;
    float rateY = (1.0f - sizeY) * 0.5f;
    float width = 640.0f;
    float height = 448.0f;
    float left = width * rateX;
    float top = height * rateY;
    float right = width * (1.0f - rateX);
    float bottom = height * (1.0f - rateY);
    DrawHelper::instance_->mLayer = RenderManager::LAYER_DEBUG;
    DrawHelper::instance_->DrawD2Line(left, top, right, top, 0.0f, color);
    DrawHelper::instance_->DrawD2Line(right, top, right, bottom, 0.0f, color);
    DrawHelper::instance_->DrawD2Line(right, bottom, left, bottom, 0.0f, color);
    DrawHelper::instance_->DrawD2Line(left, bottom, left, top, 0.0f, color);
    DrawHelper::instance_->mLayer = RenderManager::LAYER_2D_OBJECT;
}

inline void RenderManager::CalcTextureMatrices() {
    mTextureMatrices[2] = CalcProjectionMatrix(TEX_MATRIX_MAPPING_ENVIRONMENT, -1, -1, 0);
    if (mUseReflectionCamera != 0) {
        Matrix3x4 inverse = mCamera.mInverseViewMtx;
        inverse.ClearTranslation();
        Matrix3x4 view = mReflectionCamera.mViewMtx;
        view.ClearTranslation();
        mTextureMatrices[2] = mTextureMatrices[2] * (view * inverse);
    }
    mTextureMatrices[0] = CalcProjectionMatrix(TEX_MATRIX_MAPPING_LIGHT, -1, -1, 0);
    mTextureMatrices[1] = CalcProjectionMatrix(TEX_MATRIX_MAPPING_HALF_VECTOR, -1, -1, 0);
    mTextureMatrices[3] = CalcProjectionMatrix(TEX_MATRIX_MAPPING_CAMERA, -1, -1, 0);
    mTextureMatrices[4].SetIdentity();
}

// 0x800BECF0 and 0x800BEDA8: sort the keys of a layer, one byte after the other. Templates: the game has them between
// 0x800BDBC8 and the std::sort of the same function, where the compiler writes instances. The names are descriptive.
template <typename T>
void RadixSortPass(int shift, const T* source, T* destination, unsigned int count) {
    int positions[256];
    memset(positions, 0, sizeof(positions));
    const T* key = source;
    for (unsigned int i = count; i != 0; i--) {
        positions[(key->mKey >> shift) & 0xFF]++;
        key++;
    }
    int position = 0;
    int* p = positions;
    for (int i = 0; i < 256; i++) {
        int size = *p;
        *p = position;
        position += size;
        p++;
    }
    for (unsigned int i = count; i != 0; i--) {
        destination[positions[(source->mKey >> shift) & 0xFF]++] = *source;
        source++;
    }
}

template <typename T>
void RadixSort(T* keys, unsigned int count) {
    // Raw memory, so that the template doesn't construct 4096 elements. The code of the game addresses it as bytes; an
    // array of T, a boost::array and a static_vector all give other code.
    unsigned char memory[4096 * sizeof(T)];
    T* buffer = (T*)memory;
    RadixSortPass(0, keys, buffer, count);
    RadixSortPass(8, buffer, keys, count);
    RadixSortPass(16, keys, buffer, count);
    RadixSortPass(24, buffer, keys, count);
}

// Whether a list has a model, and not only effects.
static bool HasModel(const RenderCommand* list) {
    const int EFFECT_RENDER_TYPE = 2;  // IRender::GetRenderType
    for (const RenderCommand* command = list; command != 0; command = command->mNext) {
        if (command->mRender != 0 && command->mRender->GetRenderType() != EFFECT_RENDER_TYPE) {
            return true;
        }
    }
    return false;
}

Camera RenderManager::MakeDrawCamera(const Camera& camera) {
    Camera result(camera);
    if (camera.mProjection == Camera::CAM_PROJECTION_PERSPECTIVE) {
        const float farClip = tns::draw_distance::scaleFarClip(camera.GetFarClip());
        if (farClip != camera.GetFarClip()) {
            result.ChangeFarClip(farClip);
        }
    }
    return result;
}

void RenderManager::SetCamera(const Camera& camera) {
    mCamera = camera;
    mDrawCamera = MakeDrawCamera(camera);
}

void RenderManager::Render() {
    GraphicsDevice* device = GraphicsDevice::Order();

    {
        SimpleVector<RenderCommand*> commands;
        for (int i = 0; i < LAYER_NUM; i++) {
            commands.reserve(mListSizes[i]);
            if (mLists[i] != 0) {
                commands.erase_all();
                for (RenderCommand* command = mLists[i]; command != 0; command = command->mNext) {
                    commands.push_back(command);
                }
                std::sort(commands.begin(), commands.end(), CompareDepth());
                for (unsigned int j = 0; j < commands.size(); j++) {
                    if (j == commands.size() - 1) {
                        commands[j]->mNext = 0;
                    } else {
                        commands[j]->mNext = commands[j + 1];
                    }
                }
                mLists[i] = commands[0];
            }
        }
    }

    if (RenderConfig::instance_->mDebugParam.mDraw43Area != 0 && device->mIsWide != 0) {
        float wide = 514.2857f;
        float width = 640.0f;
        float height = 448.0f;
        float left = (width - wide) * 0.5f;
        float right = width - (width - wide) * 0.5f;
        float top = 0.0f;
        float bottom = height;
        DrawHelper::instance_->mLayer = RenderManager::LAYER_DEBUG;
        DrawHelper::instance_->DrawD2Line(right, top, right, bottom, 0.0f, 0xFFFF0000);
        DrawHelper::instance_->DrawD2Line(left, bottom, left, top, 0.0f, 0xFFFF0000);
        DrawHelper::instance_->mLayer = RenderManager::LAYER_2D_OBJECT;
    }
    if (RenderConfig::instance_->mDebugParam.mDrawSafeArea != 0) {
        DrawSafeArea(0.844f, 0.808f, 0xFFFFFF00);
        DrawSafeArea(0.87f, 0.87f, 0xFFFFFFFF);
    }

    if (device->IsSkippingOddRetrace() && tns::frame_rate::beginUpdate()) {
        if (PictureMotion::Begin(this)) {
            float rate;
            while (tns::frame_rate::nextPicture(rate)) {
                PictureMotion::Apply(this, rate);
                tns::frame_rate::gIsBetween = true;
                DrawViews();
                tns::frame_rate::gIsBetween = false;
                PictureMotion::Restore(this);
                device->ShowPicture();
            }
        }
        PictureMotion::Record(this);
    } else {
        PictureMotion::Clear();
    }

    DrawViews();
    memset(mLists, 0, sizeof(mLists));
    memset(mListSizes, 0, sizeof(mListSizes));
    mCommands.Clear();
    DrawHelper::instance_->mCommands.Clear();
    mResolveCommands.clear();
    mReflectionEnabled = 0;
    mBeforeShowCallback();
    device->EndFrame();
    mAfterShowCallback();
}

void RenderManager::DrawViews() {
    if (!mIsSplit) {
        DrawPicture();
        return;
    }
    static tns::NeverDestroyed<RenderLists> s_lists;
    RenderLists& lists = s_lists.get();
    const auto finishView = [this](int player) {
        // As GraphicsDevice::EndFrame
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
        GXSetColorUpdate(GX_TRUE);
        if (gHostFinishView != nullptr) {
            gHostFinishView(player);
        }
        if (player == 0) {
            CopyFrameBuffer(GX_TRUE);  // only to clear it, with the color that BeginFrame has set
        }
    };

    lists.Save(this);
    KeepView(VIEW_FIRST);
    DrawPicture();
    finishView(0);

    // What goes on with each picture has already done so
    const bool isBetween = tns::frame_rate::gIsBetween;
    lists.Restore(this);
    SwapCameras();
    KeepView(VIEW_SECOND);
    tns::frame_rate::gIsBetween = true;
    mIsSecondPicture = true;
    DrawPicture();
    mIsSecondPicture = false;
    tns::frame_rate::gIsBetween = isBetween;
    SwapCameras();
    finishView(1);
}

void RenderManager::DrawPicture() {
    GraphicsDevice* device = GraphicsDevice::Order();
    const bool isBetween = tns::frame_rate::isBetween();

    PostFxManager::instance_->FreeBuffers();
    device->mClearColor = RenderConfig::instance_->GetClearColor().ToArgb();
    device->BeginFrame();
    SetScene(0);
    if (!isBetween) {
        mFrameBeginCallback();
    }
    mUnk0FC = Vector2(0.0f, 0.0f);
    GraphicsDevice::instance_->ResetViewport();
    if (RenderConfig::instance_->mDebugParam.mDrawLight != 0 && !isBetween) {
        LightList::instance_->DrawDebug();
    }

    for (int i = 0; i < LAYER_NUM; i++) {
        if (i == LAYER_SHADOW && RenderConfig::instance_->GetShadowParams().mEnabled == 0) {
            continue;
        }
        if (i == 4 && mReflectionEnabled == 0) {
            continue;
        }
        mLayerNo = i;
        if (mLayers[i] != 0 && mLayers[i]->IsEnabled()) {
            mLayers[i]->Prepare(mLists[i]);
        }
    }

    CalcTextureMatrices();

    // Menus and movies without the world behind them get no effects
    const bool hasWorld = mLayers[LAYER_3D_OBJECT] != 0 && mLayers[LAYER_3D_OBJECT]->IsEnabled() &&
                          HasModel(mLists[LAYER_3D_OBJECT]);

    LCEnable();
    for (int i = 0; i < LAYER_NUM; i++) {
        mIsFogSet = 0;
        if (i == LAYER_SHADOW && RenderConfig::instance_->GetShadowParams().mEnabled == 0) {
            continue;
        }
        if (i == 4 && mReflectionEnabled == 0) {
            continue;
        }
        mLayerNo = i;
        if (mLayers[i] != 0 && mLayers[i]->IsEnabled() && mLists[i] != 0) {
            mMeshIndices.clear();
            mMeshCommands.clear();
            mLayers[i]->Begin();
            mLayers[i]->Render(mLists[i]);
            if (RenderConfig::instance_->mDeferredSort != 0 && !mMeshCommands.empty()) {
                RadixSort(mMeshIndices.begin(), mMeshIndices.size());
            }
            for (unsigned int j = 0; j < mMeshCommands.size(); j++) {
                DrawMeshCommand(&mMeshCommands[mMeshIndices[j].mIndex], 0.0f);
            }
            mLayers[i]->RenderDeferred(mLists[i]);
            mLayers[i]->End();
        }
        if (hasWorld) {
            if (i == LAYER_3D_OBJECT) {
                DrawPictureEffect(gHostDrawAmbientOcclusion, mDrawCamera);
            } else if (i == LAYER_EFFECT) {
                DrawPictureEffect(gHostAntiAlias, mDrawCamera);
            } else if (i == LAYER_POST_FX) {
                // Before the resolves, so that a fade starts with the picture that the player saw
                DrawPictureEffect(gHostFinishPicture, mDrawCamera);
            }
        }
        for (unsigned int j = 0; j < mResolveCommands.size(); j++) {
            if (i == mResolveCommands[j].mLayer) {
                device->CopyFrameBuffer(mResolveCommands[j].mTexture);
            }
        }
    }
    LCDisable();

    if (!isBetween) {
        mLayersEndCallback();
    }
}

void RenderManager::fn_800BFAC4() {}

Vector3 RenderManager::GetScreenPosition(const Vector3& position) const {
    Vector3 result = GetFrameBufferPosition(position);
    tns::widescreen::toLayout(result.x, result.y, GraphicsDevice::instance_->GetWidth(),
                              GraphicsDevice::instance_->GetHeight());
    return result;
}

Vector3 RenderManager::GetFrameBufferPosition(const Vector3& position) const {
    float projection[7];
    projection[0] = 0.0f;
    projection[1] = mCamera.GetProjectionMtx().m[0][0];
    projection[2] = mCamera.GetProjectionMtx().m[0][2];
    projection[3] = mCamera.GetProjectionMtx().m[1][1];
    projection[4] = mCamera.GetProjectionMtx().m[1][2];
    projection[5] = mCamera.GetProjectionMtx().m[2][2];
    projection[6] = mCamera.GetProjectionMtx().m[2][3];
    float viewport[6];
    GXGetViewportv(viewport);
    Vector3 result;
    GXProject(position.x, position.y, position.z, mCamera.mViewMtx.m, projection, viewport, &result.x, &result.y,
              &result.z);
    return result;
}

void RenderManager::DrawFullScreen() {
    DrawScreenQuad(0.0f, 0.0f, Color(1.0f, 1.0f, 1.0f, 1.0f));
}

void RenderManager::DrawScreenQuad(float x, float y, Color color) {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    DrawQuad(x, y, color, width, height);
}

void RenderManager::DrawQuad(float x, float y, Color topLeft, Color topRight, Color bottomLeft, Color bottomRight,
                             int width, int height) {
    static float farClip = -16777215.0f;
    static float z = 1.0f;
    GraphicsDevice* device = GraphicsDevice::instance_;
    StateBlock state = device->mState;
    device->SetZMode(1, GX_ALWAYS, 0);
    GraphicsDevice::instance_->ApplyRenderStates();

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXColor color0 = ArgbToGXColor(topLeft.ToArgb());
    GXColor color1 = ArgbToGXColor(topRight.ToArgb());
    GXColor color2 = ArgbToGXColor(bottomLeft.ToArgb());
    GXColor color3 = ArgbToGXColor(bottomRight.ToArgb());
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

    Mtx44 projection;
    C_MTXOrtho(projection, 0.0f, (float)height, 0.0f, (float)width, 0.0f, farClip);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    Mtx view;
    PSMTXIdentity(view);
    GXLoadPosMtxImm(view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(x, y, z);
    GXColor4u8(color0.r, color0.g, color0.b, color0.a);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition3f32(width + x, y, z);
    GXColor4u8(color1.r, color1.g, color1.b, color1.a);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition3f32(width + x, height + y, z);
    GXColor4u8(color3.r, color3.g, color3.b, color3.a);
    GXTexCoord2f32(1.0f, 1.0f);
    GXPosition3f32(x, height + y, z);
    GXColor4u8(color2.r, color2.g, color2.b, color2.a);
    GXTexCoord2f32(0.0f, 1.0f);
    GXEnd();
    GraphicsDevice::instance_->SetRenderStates(state);
}

void RenderManager::CopyFrameBuffer(int clear) {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, GX_TF_RGBA8, GX_FALSE);
    GXCopyTex(mFrameBuffer.mBuffer, clear);
    GXPixModeSync();
}

void RenderManager::CopyDepth(int clear, int format) {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, (GXTexFmt)format, GX_FALSE);
    GXCopyTex(mDepthBuffer, clear);
    GXPixModeSync();
    if (format != GX_TF_Z24X8) {
        GXInitTexObj(&mDepthTexture, mDepthBuffer, width, height, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&mDepthTexture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    } else {
        GXInitTexObj(&mDepthTexture, mDepthBuffer, width, height, GX_TF_Z24X8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&mDepthTexture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    }
}

void RenderManager::SetFog(const FogSettings& fog) {
    if (RenderConfig::instance_->mDebugParam.mDisableFog != 0) {
        ClearFog();
        return;
    }
    if (mIsFogSet != 0 && fog.mMode == mFog.mMode && fog.mStart == mFog.mStart && fog.mEnd == mFog.mEnd &&
        fog.mColor.r == mFog.mColor.r && fog.mColor.g == mFog.mColor.g && fog.mColor.b == mFog.mColor.b) {
        return;
    }
    mFog = fog;
    mIsFogSet = 1;
    GXFogType type = GX_FOG_NONE;
    switch (mFog.mMode) {
    case FogSettings::MODE_NONE:
        type = GX_FOG_NONE;
        break;
    case FogSettings::MODE_LIN:
        type = GX_FOG_PERSP_LIN;
        break;
    case FogSettings::MODE_EXP:
        type = GX_FOG_PERSP_EXP;
        break;
    case FogSettings::MODE_EXP2:
        type = GX_FOG_PERSP_EXP2;
        break;
    case FogSettings::MODE_REVEXP:
        type = GX_FOG_PERSP_REVEXP;
        break;
    case FogSettings::MODE_REVEXP2:
        type = GX_FOG_PERSP_REVEXP2;
        break;
    }
    GXSetFog(type, mFog.mStart, mFog.mEnd, mDrawCamera.GetNearClip(), mDrawCamera.GetFarClip(), mFog.mColor);
}

void RenderManager::ClearFog() {
    if (mIsFogSet != 0) {
        mIsFogSet = 0;
        GXColor color = {0};
        GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, mDrawCamera.GetNearClip(), mDrawCamera.GetFarClip(), color);
    }
}

Matrix3x4 RenderManager::GetTextureMatrix(int kind, int cameraNo, int lightNo, const Sphere* sphere) const {
    switch (kind) {
    case TEX_MATRIX_MAPPING_ENVIRONMENT:
        return mTextureMatrices[2];
    case TEX_MATRIX_MAPPING_LIGHT:
        return mTextureMatrices[0];
    case TEX_MATRIX_MAPPING_HALF_VECTOR:
        return mTextureMatrices[1];
    case TEX_MATRIX_MAPPING_CAMERA:
        if (cameraNo <= 0) {
            return mTextureMatrices[3];
        }
        return CalcProjectionMatrix(TEX_MATRIX_MAPPING_CAMERA, cameraNo, lightNo, sphere);
    }
    return mTextureMatrices[4];
}

int RenderManager::IsBoxVisible(const AABB& box) const {
    if (mLayers[LAYER_OCCLUSION_CPU] != 0) {
        return !static_cast<LayerOcclusionCPU*>(mLayers[LAYER_OCCLUSION_CPU])->IsHidden(box);
    }
    return 1;
}

Texture& RenderManager::GetReflectTexture() {
    return static_cast<LayerReflect*>(mLayers[LAYER_REFLECT])->GetTexture();
}

Texture& RenderManager::GetReflectTexture2() {
    return static_cast<LayerReflect*>(mLayers[LAYER_OUTLINE_COLOR])->GetTexture();
}

// Changes one texture from lines to blocks. The sizes of the blocks are given as shifts, the widths in bytes.
// 0x800C0AA4, name descriptive
static void LinesToBlocks(unsigned char* data, unsigned int width, unsigned int height, int blockWidth, int blockHeight,
                          unsigned int blockSize, unsigned int lineSize, unsigned char* buffer) {
    unsigned int columns = width >> blockWidth;
    unsigned int rows = height >> blockHeight;
    unsigned int size = lineSize << blockHeight;
    unsigned int y;
    unsigned char* destination = data;
    for (y = 0; y < rows; y++) {
        memcpy(buffer, destination, size);
        for (unsigned int x = 0; x < columns; x++) {
            unsigned char* source = &buffer[x * blockSize];
            for (unsigned int line = 0; line < 1 << blockHeight; line++) {
                for (unsigned int i = 0; i < blockSize; i++) {
                    destination[i] = source[i];
                }
                destination += blockSize;
                source += lineSize;
            }
        }
    }
}

// The opposite of atn::LinesToBlocks.
// 0x800C0BF8, name descriptive
static void BlocksToLines(unsigned char* data, unsigned int width, unsigned int height, int blockWidth, int blockHeight,
                          unsigned int blockSize, unsigned int lineSize, unsigned char* buffer) {
    unsigned int columns = width >> blockWidth;
    unsigned int rows = height >> blockHeight;
    unsigned int size = lineSize << blockHeight;
    unsigned int y;
    unsigned int x;
    unsigned int line;
    unsigned int i;
    unsigned char* source = data;
    for (y = 0; y < rows; y++) {
        unsigned char* start = source;
        for (x = 0; x < columns; x++) {
            unsigned char* destination = &buffer[x * blockSize];
            for (line = 0; line < 1 << blockHeight; line++) {
                for (i = 0; i < blockSize; i++) {
                    destination[i] = source[i];
                }
                destination += lineSize;
                source += blockSize;
            }
        }
        memcpy(start, buffer, size);
    }
}

int EncodeTexture(unsigned char* data, int format, unsigned int width, unsigned int height) {
    unsigned char buffer[0x2000];
    switch (format) {
    case GX_TF_I4:
    case GX_TF_C4:
        LinesToBlocks(data, width, height, 3, 3, 4, width >> 1, buffer);
        DCFlushRange(data, width * height >> 1);
        break;
    case GX_TF_I8:
    case GX_TF_IA4:
    case GX_TF_C8:
        LinesToBlocks(data, width, height, 3, 2, 8, width, buffer);
        DCFlushRange(data, width * height);
        break;
    case GX_TF_IA8:
    case GX_TF_RGB565:
    case GX_TF_RGB5A3:
        LinesToBlocks(data, width, height, 2, 2, 8, width << 1, buffer);
        DCFlushRange(data, width * height << 1);
        break;
    case GX_TF_RGBA8: {
        unsigned int columns, rows, y, size, lineSize;
        lineSize = width * 4;
        columns = width >> 2;
        rows = height >> 2;
        size = width << 4;
        unsigned char* pixels = data;
        for (y = 0; y < rows; y++) {
            memcpy(buffer, pixels, size);
            for (unsigned int x = 0; x < columns; x++) {
                unsigned char* source = &buffer[x * 16];
                for (int line = 0; line < 4; line++) {
                    for (int i = 0; i < 4; i++) {
                        pixels[i * 2] = source[i * 4];
                        pixels[i * 2 + 1] = source[i * 4 + 1];
                        pixels[i * 2 + 32] = source[i * 4 + 2];
                        pixels[i * 2 + 33] = source[i * 4 + 3];
                    }
                    pixels += 8;
                    source += lineSize;
                }
                pixels += 32;
            }
        }
        DCFlushRange(data, width * height << 2);
        break;
    }
    }
    return 1;
}

int DecodeTexture(unsigned char* data, int format, unsigned int width, unsigned int height) {
    unsigned char buffer[0x2000];
    switch (format) {
    case GX_TF_I4:
    case GX_TF_C4:
        BlocksToLines(data, width, height, 3, 3, 4, width >> 1, buffer);
        DCFlushRange(data, width * height >> 1);
        break;
    case GX_TF_I8:
    case GX_TF_IA4:
    case GX_TF_C8:
        BlocksToLines(data, width, height, 3, 2, 8, width, buffer);
        DCFlushRange(data, width * height);
        break;
    case GX_TF_IA8:
    case GX_TF_RGB565:
    case GX_TF_RGB5A3:
        BlocksToLines(data, width, height, 2, 2, 8, width << 1, buffer);
        DCFlushRange(data, width * height << 1);
        break;
    case GX_TF_RGBA8:
    case GX_TF_Z24X8: {
        unsigned int columns, rows, y, size, lineSize;
        lineSize = width * 4;
        columns = width >> 2;
        rows = height >> 2;
        size = width << 4;
        unsigned char* pixels = data;
        for (y = 0; y < rows; y++) {
            unsigned char* start = pixels;
            for (unsigned int x = 0; x < columns; x++) {
                unsigned char* destination = &buffer[x * 16];
                for (int line = 0; line < 4; line++) {
                    for (int i = 0; i < 4; i++) {
                        destination[i * 4] = pixels[i * 2];
                        destination[i * 4 + 1] = pixels[i * 2 + 1];
                        destination[i * 4 + 2] = pixels[i * 2 + 32];
                        destination[i * 4 + 3] = pixels[i * 2 + 33];
                    }
                    pixels += 8;
                    destination += lineSize;
                }
                pixels += 32;
            }
            memcpy(start, buffer, size);
        }
        DCFlushRange(data, width * height << 2);
        break;
    }
    }
    return 1;
}

Scene* RenderManager::FindScene(Sphere sphere) const {
    if (mSceneCallback) {
        Scene* scene = mSceneCallback(sphere, mSceneCallbackParam);
        if (scene != 0) {
            return scene;
        }
    }
    return mScene;
}

Scene* RenderManager::FindCameraScene() const {
    Sphere sphere;
    sphere.mCenter = mUseCameraPosition != 0 ? mCamera.GetPosition() : mCamera.GetTarget();
    sphere.mRadius = 1.0f;
    return FindScene(sphere);
}

void RenderManager::AddResolveTexture(Texture* texture, int layer) {
    ResolveCommand command = {texture, layer};
    mResolveCommands.push_back(command);
}

float RenderManager::GetHiddenRate(const AABB& box) const {
    if (mLayers[LAYER_OCCLUSION_CPU] != 0) {
        return static_cast<LayerOcclusionCPU*>(mLayers[LAYER_OCCLUSION_CPU])->GetHiddenRate(box);
    }
    return 0.0f;
}

Scene* RenderManager::GetMainScene() const {
    return sMainScene;
}

}  // namespace atn
