#pragma once
#ifndef ATN_RENDERMANAGER_H
#define ATN_RENDERMANAGER_H

#include "atn/AABB.h"
#include "atn/Camera.h"
#include "atn/CommandBuffer.h"
#include "atn/Color.h"
#include "atn/Matrix3x4.h"
#include "atn/RenderConfig.h"
#include "atn/Sphere.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"

#include <revolution/GX.h>

#include <boost/function.hpp>

#include "atn/ModelBase.h"

namespace atn {

class CoverageMap;
class IRender;
class IRenderLayer;
class Light;
class Material;
class TextureProjectEffect;
class Scene;
class VertexDescriptor;
struct MeshChunk;
struct RenderCommand;
struct StreamArrayDesc;

// One piece of a model that waits to be drawn, sizeof 0x4C. The LayerZPrePass and Layer3D passes collect them in the
// RenderManager (0x8009D648) and 0x8009DE60 draws them. The class name is in LastWorld_tools.rso
// (static_vector<, 4096>).
struct DeferredMeshCommand {
    DeferredMeshCommand(int flags = 0, const Material* material = 0, const MeshChunk* mesh = 0,
                        const Matrix3x4* matrices = 0, Scene* scene = 0, const VertexDescriptor* descriptor = 0,
                        const StreamArrayDesc* arrays = 0, CoverageMap* coverageMap = 0,
                        Color color = Color(1.0f, 1.0f, 1.0f, 1.0f), const TextureProjectEffect* projection = 0,
                        ModelBase::SwapParamPack swapParamPack = ModelBase::SwapParamPack())
        : mFlags(flags), mMaterial(material), mMesh(mesh), mScene(scene), mMatrices(matrices), mDescriptor(descriptor),
          mArrays(arrays), mCoverageMap(coverageMap), mColor(color), mProjection(projection), mName(""),
          mSwapParamPack(swapParamPack) {
        CalcKey();
    }

    void CalcKey();  // 0x800BC438, name descriptive: makes the sort key

    unsigned int mKey;          // +0x00: order of the material, material, flags
    int mFlags;                 // +0x04
    const Material* mMaterial;  // +0x08
    const MeshChunk* mMesh;     // +0x0C
    Scene* mScene;              // +0x10
    const Matrix3x4* mMatrices;           // +0x14: ModelDraw::mDrawMtx
    const VertexDescriptor* mDescriptor;  // +0x18
    const StreamArrayDesc* mArrays; // +0x1C
    CoverageMap* mCoverageMap;           // +0x20: for the flag 4
    Color mColor;                        // +0x24
    const TextureProjectEffect* mProjection;  // +0x34: for the flag 0x20
    const char* mName;                   // +0x38
    ModelBase::SwapParamPack mSwapParamPack;  // +0x3C
};

// Entry of the list that is sorted instead of the commands. The name is in LastWorld_tools.rso (static_vector<, 4096>).
struct DeferredMeshIndex {
    unsigned int mKey;    // +0x00: DeferredMeshCommand::mKey
    unsigned int mIndex;  // +0x04: number of the command
};

// Lights, layers and queues of the renderer, sizeof 0x54968 (allocated in
// RenderManager::CreateInstance). Also the argument of
// IRender::Render and Prerender.
// Member names without a source in their comment are descriptive.
class RenderManager {
public:
    // Indexes of mLayers in the order in which they are drawn, also values of mKind. Names from the classes of the
    // layers and the names that the constructor gives them (3D Object, 2D Effect and so on); Model draws
    // mOutlineColorMaterialSet for LAYER_OUTLINE_COLOR, and the second layer of LayerPostFx is told apart by its place
    // behind the 2D layers.
    enum {
        LAYER_OCCLUSION_CPU = 0,
        LAYER_COMPOSITE = 1,
        LAYER_PRERENDER = 2,
        LAYER_SHADOW = 3,
        LAYER_REFLECT = 4,
        LAYER_OUTLINE_COLOR = 5,     // never created
        LAYER_3D_OBJECT = 6,
        LAYER_Z_PRE_PASS = 7,
        LAYER_3D_ALPHA = 8,
        LAYER_POST_3D = 9,
        LAYER_3D_OUTLINE = 10,
        LAYER_EFFECT = 11,
        LAYER_2D_EFFECT = 12,
        LAYER_3D_DEBUG = 13,
        LAYER_POST_FX = 14,
        LAYER_2D_BLUR = 15,
        LAYER_2D_3D = 16,
        LAYER_POST_FX_OVER_2D = 17,  // dialogs move the effects here
        LAYER_2D_OBJECT = 18,        // where D2A_Task and DrawHelper draw
        LAYER_DEBUG = 19,
        LAYER_NUM = 20
    };
    // Not in the game: the pictures of a split screen (CoopPlayers), also bits.
    enum { VIEW_NONE = 0, VIEW_FIRST = 1, VIEW_SECOND = 2, VIEW_BOTH = 3 };
    // Function that is called at one point of a frame. main sets functions of the type void (*)(void*), see the type
    // information at 0x80756168. The name is in LastWorld_tools.rso, assigned by elimination.
    struct FrameCallbackEntry {
        typedef boost::function<void(void*)> Function;

        // 0x800BD94C
        FrameCallbackEntry(Function function = Function(), void* arg = 0) : mFunction(function), mArg(arg) {}

        // Inlined in RenderManager::Render, the name is descriptive.
        bool IsSet() const { return !mFunction.empty(); }
        // The call in RenderManager::Render tests the function through a reference, the name is descriptive.
        const Function& GetFunction() const { return mFunction; }

        void operator()() const {
            if (IsSet()) {
                GetFunction()(mArg);
            }
        }

        Function mFunction;  // +0x00
        void* mArg;          // +0x14
    };

    // Texture that gets a copy of the frame buffer after a layer. The name is in LastWorld_tools.rso
    // (static_vector<, 8>).
    struct ResolveCommand {
        Texture* mTexture;  // +0x00
        int mLayer;         // +0x04
    };

    static void CreateInstance();  // 0x800BC798, name descriptive: creates the RenderConfig and this class
    RenderManager();               // 0x800BC874
    // 0x800BD9C0, name descriptive: allocates the memory for the commands of the lists and the textures of the screen
    // size. The second argument is not used; main (0x8047AB98) gives an empty string.
    void Create(int commandSize, const std::string& unused);

    // 0x80479EA0, name descriptive
    void SetFrameBeginCallback(FrameCallbackEntry::Function function, void* arg) {
        mFrameBeginCallback = FrameCallbackEntry(function, arg);
    }
    // 0x8047A158, name descriptive
    void SetLayersEndCallback(FrameCallbackEntry::Function function, void* arg) {
        mLayersEndCallback = FrameCallbackEntry(function, arg);
    }

    void SetScene(Scene* scene);  // 0x800BDB40, name descriptive: sets mScene, null for the main scene
    // Queues an object for the given layer; the float is its sort depth.
    void AddRender(IRender* render, int layer, float depth);  // 0x800BDB58
    void Render();                                            // 0x800BDBC8, name descriptive: draws one frame
    // Draws the lists. Not in the game as a function of its own: with the setting "frame_rate" Render does this more
    // than once. The additional pictures (tns::frame_rate::isBetween) are not the ones that the callbacks wait for.
    void DrawPicture();
    // DrawPicture, or for a split screen one picture for each player, side by side.
    void DrawViews();
    // Splits the screen from the lists that are filled now on, or not anymore. `other` is what the second player sees;
    // the first one has mCamera.
    void StartSplit(const Camera& other);
    void EndSplit();
    bool IsSplit() const { return mIsSplit; }
    void SetOtherCamera(const Camera& camera) {
        mOtherCamera = camera;
        mOtherDrawCamera = MakeDrawCamera(camera);
    }
    const Camera& GetOtherCamera() const { return mOtherCamera; }
    void SwapCameras();  // the camera of the second player becomes that of the first one, and the other way round
    // Whether the second player sees the place. The lists have everything that one of the two sees.
    bool IsInOtherView(const Sphere& sphere) const {
        return mIsSplit && mOtherDrawCamera.GetFrustum().IsInside(sphere);
    }
    bool IsInOtherView(const AABB& box) const { return mIsSplit && mOtherDrawCamera.GetFrustum().IsVisible(box); }
    // From the camera, squared. On a split screen from the nearer one of the two.
    float GetViewSquareDistance(const Vector3& position) const {
        const float distance = (mCamera.GetPosition() - position).GetSquareLength();
        const float other = mIsSplit ? (mOtherCamera.GetPosition() - position).GetSquareLength() : distance;
        return other < distance ? other : distance;
    }
    // 0x800BFAC4, empty; called once per frame by main behind ErrorMessage::Update. RenderConfig has the switches
    // "Show GPU Info" and "ScreenShot", which nothing reads; whether one of them belonged here is unknown.
    void fn_800BFAC4();
    // Where a point of the world is in the layout of the 2D layers.
    Vector3 GetScreenPosition(const Vector3& position) const;  // 0x800BFAC8
    // The same in the frame buffer. Of the port: only the setting aspect makes a difference.
    Vector3 GetFrameBufferPosition(const Vector3& position) const;

    // Rectangles in pixels with the texture and the TEV stages that are set.
    void DrawFullScreen();  // 0x800BFB70, name descriptive: the whole screen
    void DrawScreenQuad(float x, float y, Color color);  // 0x800BFC18, name descriptive: of the size of the screen
    // One color for the four corners. Inlined in RenderManager::DrawScreenQuad and PostFxRain::PostFxRain.
    void DrawQuad(float x, float y, Color color, int width, int height) {
        DrawQuad(x, y, color, color, color, color, width, height);
    }
    // 0x800BFCB4, name descriptive
    void DrawQuad(float x, float y, Color topLeft, Color topRight, Color bottomLeft, Color bottomRight, int width,
                  int height);

    void CopyFrameBuffer(int clear);          // 0x800C0508, name descriptive: copies the frame buffer to mFrameBuffer
    void CopyDepth(int clear, int format);    // 0x800C0590, name descriptive: copies the depth buffer to mDepthTexture

    void SetFog(const FogSettings& fog);  // 0x800C06B0, name descriptive: sets the fog unless it is set already
    void ClearFog();                      // 0x800C08B0, name descriptive: turns it off
    // 0x800C0900, name descriptive: texture matrix for one kind of coordinates (atn/TextureMatrix.h);
    // the last three are for CalcProjectionMatrix.
    Matrix3x4 GetTextureMatrix(int kind, int cameraNo, int lightNo, const Sphere* sphere) const;

    int IsBoxVisible(const AABB& box) const;     // 0x800C0A50, name descriptive: 0 if the box is hidden by an occluder
    Texture& GetReflectTexture();                // 0x800C0A8C, name descriptive: picture of the first LayerReflect
    Texture& GetReflectTexture2();  // 0x800C0A98, name descriptive: of LAYER_OUTLINE_COLOR, which is never made
    Scene* FindScene(Sphere sphere) const;       // 0x800C122C, name descriptive: scene of an object
    Scene* FindCameraScene() const;              // 0x800C1424, name descriptive
    void AddResolveTexture(Texture* texture, int layer);  // 0x800C1660
    float GetHiddenRate(const AABB& box) const;  // 0x800C169C, name descriptive: which part of the box is hidden
    Scene* GetMainScene() const;                 // 0x800C16B4, name descriptive: returns the main scene

    // Also out of line at 0x80116BD4, inlined at 0x80301B58; the name is descriptive.
    void SetCamera(const Camera& camera);
    // inlined in LayerShadow::Prepare; the name is descriptive
    void SetShadowCamera(const Camera& camera) { mShadowCamera = camera; }
    const Camera& GetCamera() const { return mCamera; }                 // 0x800F7258, name descriptive
    // The same camera with the far plane of the setting "draw_distance", which is that of the game by default. Only for
    // what is drawn and how: the game itself asks GetCamera.
    const Camera& GetDrawCamera() const { return mDrawCamera; }
    static Camera MakeDrawCamera(const Camera& camera);
    bool IsDrawnFurther() const { return mDrawCamera.GetFarClip() != mCamera.GetFarClip(); }
    IRenderLayer* GetLayer(int index) const { return mLayers[index]; }  // 0x804ABEEC, name descriptive
    Texture& GetFrameBuffer() { return mFrameBuffer; }  // 0x804ABF44, name descriptive
    void EnableReflectionCamera() { mUseReflectionCamera = 1; }  // 0x8052C6C4, name descriptive
    // 0x8052C6D0; the name is descriptive
    void SetReflectionCamera(const Camera& camera) { mReflectionCamera = camera; }

    // 0x804848C4, name in LastWorld_tools.rso: first light of mScene
    Light* GetKeyLight() { return mScene->GetLight(0); }

    // Inlined in eff::DrawModelsAndStrips, where both read instance_; the names are descriptive.
    int GetQueueEnabled() const { return mQueueEnabled; }
    void SetQueueEnabled(int value) { mQueueEnabled = value; }

    // Inlined twice in ModelDraw::DrawMesh, the name is descriptive.
    void AddMeshCommand(const DeferredMeshCommand& command) {
        DeferredMeshIndex index = {command.mKey, mMeshCommands.size()};
        mMeshIndices.push_back(index);
        mMeshCommands.push_back(command);
    }

    // Inlined in ModelDraw::DrawMesh, the name is descriptive.
    bool IsFull() const { return mMeshCommands.full() ? true : false; }
    bool HasQueue() const { return mQueueEnabled && !IsFull(); }

    // 0x8008B964, name in LastWorld_tools.rso, assigned by elimination
    static RenderManager* Order() { return instance_; }
    Scene* GetScene() { return mScene; }  // 0x804923AC, name in LastWorld_tools.rso, weak in MapPartsArea.cpp
    int GetLayerNo() const { return mLayerNo; }  // 0x8008E2D4, the name is descriptive

private:
    void CreateRampTexture(GXTexObj* texture);  // 0x800BC468, name descriptive
    void CreateDepthRamp(GXTexObj* texture, int bias);  // 0x800BC618, name descriptive

    int GetNewViews(int layer) const;  // VIEW_ of a new command of the layer
    void KeepView(int view);           // takes the commands for the other player out of the lists

    void CalcTextureMatrices();  // inlined in RenderManager::Render, the name is descriptive

public:
    // Finds the scene of an object; the second argument is mSceneCallbackParam. The name is descriptive.
    typedef boost::function<Scene*(Sphere, void*)> SceneCallback;
    void SetSceneCallback(SceneCallback callback, void* arg) {  // weak at 0x8049103C, name descriptive
        mSceneCallback = callback;
        mSceneCallbackParam = arg;
    }

    static RenderManager* instance_;  // 0x8087EFB4
    static Scene* sMainScene;         // 0x8087EFB8, the name is descriptive

    IRenderLayer* mLayers[LAYER_NUM];     // +0x000: created by the constructor (RenderManager::RenderManager)
    RenderCommand* mLists[20];     // +0x050: objects of each layer
    int mListSizes[20];            // +0x0A0
    CommandBuffer mCommands;       // +0x0F0: memory for the commands of one frame
    Vector2 mUnk0FC;               // +0x0FC, never read
    // +0x104, copied member by member at 0x80301B58; the camera that is drawn. Its view matrix (+0x15C) is passed to
    // GXLoadPosMtxImm, its frustum (+0x204) is tested by Frustum::IsInside.
    Camera mCamera;
    Camera mDrawCamera;            // not in the game, see GetDrawCamera
    // Not in the game, see StartSplit.
    bool mIsSplit;
    bool mIsSecondPicture;         // DrawViews draws the picture of the second player
    int mOwnViews;                 // VIEW_ of the task that draws now, VIEW_NONE if it has none, see GetNewViews
    Camera mOtherCamera;
    Camera mOtherDrawCamera;
    int mLayerNo;                  // +0x2F8: index of the layer being drawn
    Scene* mScene;                 // +0x2FC: scene used when the model has none
    SceneCallback mSceneCallback;  // +0x300
    void* mSceneCallbackParam;     // +0x314: second argument for mSceneCallback
    Camera mShadowCamera;          // +0x318: LayerShadow copies its second camera here
    GXTexObj mDepthRamp;           // +0x50C: depth to brightness (RenderManager::CreateDepthRamp)
    unsigned short* mDepthRampBuffer;  // +0x52C
    GXTexObj mRampTexObj;          // +0x530: ramp of 256 x 1 pixels (RenderManager::CreateRampTexture)
    unsigned char* mRampBuffer;    // +0x550: pixels of mRampTexObj if it is set, 0 otherwise
    int mUseReflectionCamera;      // +0x554: mReflectionCamera is used, 1 while the camp menu is open
    Camera mReflectionCamera;      // +0x558
    Texture mFrameBuffer;          // +0x74C: name from its string, "FrameBuffer"
    GXTexObj mDepthTexture;        // +0x77C
    unsigned char* mDepthBuffer;   // +0x79C
    // +0x7A0: texture matrices, kinds 2, 3, 1, 4 and others of RenderManager::GetTextureMatrix. An array: its loop of
    // empty constructors makes the optimiser go over the next loop of the constructor (0x800BC874) once more.
    // Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
    Matrix3x4 mTextureMatrices[5];
    int mIsFogSet;                 // +0x890
    FogSettings mFog;              // +0x894: fog that is set
    FrameCallbackEntry mFrameBeginCallback;  // +0x8B0: called when a frame begins
    FrameCallbackEntry mLayersEndCallback;  // +0x8C8: called after the last layer
    FrameCallbackEntry mBeforeShowCallback;  // +0x8E0: called before the frame is shown
    FrameCallbackEntry mAfterShowCallback;  // +0x8F8: called after that
    static_vector<ResolveCommand, 8> mResolveCommands;  // +0x910
    int mQueueEnabled;                         // +0x954: cleared after the 3D and the depth layer
    static_vector<DeferredMeshIndex, 4096> mMeshIndices;  // +0x00958
    static_vector<DeferredMeshCommand, 4096> mMeshCommands;  // +0x0895C
    int mReflectionEnabled;                        // +0x54960: enables LAYER_REFLECT
    // +0x54964: selects the point of the camera for RenderManager::FindCameraScene, set while the
    // player hides (0x8036A158)
    int mUseCameraPosition;
};

// Textures of the Wii are stored in blocks. These change the order of the pixels in place: from lines to blocks and
// from blocks to lines. Both return 1.
// 0x800C0D4C, name descriptive
int EncodeTexture(unsigned char* data, int format, unsigned int width, unsigned int height);
// 0x800C0FBC, name descriptive
int DecodeTexture(unsigned char* data, int format, unsigned int width, unsigned int height);

// Declared in ModelBase, whose header comes first: DeferredMeshCommand needs the complete ModelBase::SwapParamPack.
inline Scene* ModelBase::GetScene() const {
    return mScene == 0 ? RenderManager::Order()->GetScene() : mScene;
}

}  // namespace atn

extern unsigned char gIsDepthOnly;  // set while the shadow or the depth only pass is drawn, the name is descriptive

#endif  // ATN_RENDERMANAGER_H
