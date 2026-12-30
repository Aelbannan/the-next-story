#pragma once
#ifndef ATN_MODELBASE_H
#define ATN_MODELBASE_H

#include "MemoryTag.h"
#include "atn/IRender.h"
#include "std/basic_string.h"
#include "boost/function.h"
#include "atn/AABB.h"
#include "atn/AABBTree.h"
#include "atn/Camera.h"
#include "atn/Color.h"
#include "atn/CompositedTextureHandle.h"
#include "atn/CompositeIntensityTintMulti.h"
#include "atn/LH_Material.h"
#include "atn/LH_Model.h"
#include "atn/Matrix3x4.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsScopePtr.h"
#include "atn/ModelChunk.h"
#include "atn/ModelMaterialSet.h"
#include "atn/ModelNodeVariation.h"
#include "atn/Shader.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/Scene.h"
#include "atn/Sphere.h"
#include "atn/Texture.h"
#include "atn/Vector3.h"
#include <boost/scoped_ptr.hpp>

namespace atn {

class CoverageMap;
class ITextureCompositor;
class ModelInstance;
class MotionBuffer;
class RenderManager;
class Scene;
class Vector2;
struct ModelNodeCallbackContext;

// Is every bit of flag set? Inlined in the node matrices (ModelCalcMatrix.cpp) and the model drawing (ModelDraw.cpp);
// the name and the place are descriptive.
inline bool HasFlag(unsigned int flags, unsigned int flag) {
    return (flags & flag) == flag;
}

// Texture that is projected onto a model. Copied by ModelBase::SetTextureProjectEffect, sizeof 0x1FC (0x801368A8). The
// name is in LastWorld_tools.rso, only as the argument of the same boost::scoped_ptr that ModelBase has.
class TextureProjectEffect {
public:
    // Bits of mFlags. Names descriptive.
    enum {
        FLAG_REPLACE_COLOR = 1,  // the texture takes the place of the color
        FLAG_ALPHA_TEST = 2
    };
    TextureProjectEffect() : mFlags(0) {}

    int mFlags;      // +0x00
    const Texture* mTexture;  // +0x04, not set by the constructor
    Camera mCamera;  // +0x08
};

// Drawable model without motions, sizeof 0x214 (allocated in Gun::Gun).
// Vtable 0x807788D0, constructor 0x8008A4E0, destructor 0x8008A76C.
// Member names without a source in their comment are descriptive.
class ModelBase : public IRender {
public:
    typedef boost::function<void(Matrix3x4*, const NodeChunk&, const ModelNodeCallbackContext&)> NodeCallback;

    // The type name is in LastWorld_tools.rso. SHADOW_CASTER, SHADOW_RECEIVER, COVERAGE_RECEIVER, REFLECT, REFRACT,
    // FORCE_REFLECT, OCCLUDER, INVERTED and SHADOW_PROJ are named after the texts of the debug menu
    // (AddAttributesToMindows, "Shadow Caster" at 0x80732540 and the following), OFF_RENDER_3D_OBJECT after the word
    // that sets it in the files of the map parts. The names of the others are descriptive.
    enum ATTRIBUTE_FLAG {
        ATTRIBUTE_NO_MOTION = 0x1,                    // Model does not allocate its motions
        ATTRIBUTE_OCCLUDER = 0x2,
        ATTRIBUTE_SHADOW_CASTER = 0x4,
        ATTRIBUTE_SHADOW_RECEIVER = 0x8,
        ATTRIBUTE_TRANSPARENT = 0x10,                 // has something for the layer of the transparent parts
        ATTRIBUTE_OPAQUE = 0x20,                      // has something for the layer of the opaque parts
        // while the model is not visible the motions are not calculated, only their frames go on
        ATTRIBUTE_SKIP_HIDDEN_MOTION = 0x40,
        ATTRIBUTE_INVERTED = 0x80,
        ATTRIBUTE_COVERAGE_RECEIVER = 0x100,
        ATTRIBUTE_ADD_MINDOWS = 0x200,                // the materials are added to the debug menu
        ATTRIBUTE_REFLECT = 0x400,
        ATTRIBUTE_REFRACT = 0x800,
        ATTRIBUTE_FORCE_REFLECT = 0x1000,
        ATTRIBUTE_USE_FRAME_BUFFER = 0x2000,          // a material shows the picture behind the model
        ATTRIBUTE_OUTLINE = 0x4000,                   // see SetOutline
        ATTRIBUTE_SHADOW_PROJ = 0x8000,
        ATTRIBUTE_OWN_SCENE = 0x10000,                // mScene is not chosen by the RenderManager
        ATTRIBUTE_Z_PRE_PASS = 0x20000,               // a material writes the depth first
        ATTRIBUTE_USE_REFLECTION = 0x40000,           // a material shows the reflection
        ATTRIBUTE_TEXTURE_PROJECT = 0x80000,
        ATTRIBUTE_CLOUD_MAP = 0x100000,
        ATTRIBUTE_NO_CLOUD_MAP = 0x200000,
        ATTRIBUTE_400000 = 0x400000,
        ATTRIBUTE_MATERIAL_VISIBLE = 0x800000,        // mMaterialVisible is used
        ATTRIBUTE_OFF_RENDER_3D_OBJECT = 0x1000000,   // not drawn with the opaque and the transparent parts
        ATTRIBUTE_NO_OCCLUSION = 0x2000000,           // drawn without asking the occluders
    };

    // One level of detail, sizeof 0x18.
    class Lod {
    public:
        Lod();   // 0x80089C28
        ~Lod();  // 0x80089CE4

        // Inlined in ModelBase::LoadShadowModel and AddLod, the name is descriptive.
        void LoadRequest(const char* name, float distance) {
            mHandle.LoadRequest(name);
            mDistance = distance;
            mChunk = 0;
        }

        LH_Model mHandle;        // +0x00
        ModelChunk* mChunk;      // +0x08: null until the file is loaded
        float mDistance;         // +0x0C: set by ModelBase::AddLod
        SimpleArray<int> mNodeRemap;  // +0x10: node remap table
    };

    // Texture that is composed for this model, sizeof 0x18 (allocated in ModelBase::AddTextureOverride).
    // The name is descriptive.
    struct TextureOverride {
        std::string mName;                         // +0x00: texture of the material that it replaces
        unsigned int mNameCrc;                     // +0x0C
        ITextureCompositor* mCompositor;           // +0x10: owned, null once the texture is ready
        CompositedTextureHandle mHandle;           // +0x14
    };

    // Two functions that are called before and after a command is drawn (0x8009DE60). ModelInstance uses them to change
    // the matrices. sizeof 0x10. The name is in LastWorld_tools.rso. The list there has a second type of this name,
    // ModelInstance::SwapParamPack. It is a type of its own (the compiler writes such an entry for a definition, not
    // for a typedef and not for a derived class); nothing in the game shows what it holds, so it is not declared.
    class SwapParamPack {
    public:
        typedef void (*Func)(ModelInstance* pInstance, ModelBase* pModel);

        SwapParamPack() : mBeginFunc(0), mEndFunc(0), mInstance(0), mModel(0) {}
        SwapParamPack(Func beginFunc, Func endFunc, ModelInstance* pInstance, ModelBase* pModel)
            : mBeginFunc(beginFunc), mEndFunc(endFunc), mInstance(pInstance), mModel(pModel) {}

        Func mBeginFunc;           // +0x00
        Func mEndFunc;             // +0x04
        ModelInstance* mInstance;  // +0x08
        ModelBase* mModel;         // +0x0C
    };

    // What the model is drawn with: its matrix, those of the nodes, the color and the level of detail. Built by its own
    // inline constructor, which sets the matrix to identity. ModelBase::CalcDrawMatrices reads the number of the level
    // of detail through a pointer to it. The name is descriptive.
    struct Pose {
        Pose() {
            mMtx.SetIdentity();
            mLodNo = 0;
            mColor.Set(1.0f, 1.0f, 1.0f, 1.0f);
        }

        // Null if there is no such node. The index by reference is needed by EnemyQuarkSecond::UpdateHomingSword
        // (const, by name) and by gmk::Chain::UpdateNodes (non-const, by number).
        // Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
        const Matrix3x4* GetNodeMatrix(const int& nodeNo) const { return nodeNo < 0 ? 0 : &mNodeMtx[nodeNo]; }
        Matrix3x4* GetNodeMatrix(const int& nodeNo) { return nodeNo < 0 ? 0 : &mNodeMtx[nodeNo]; }

        Matrix3x4 mMtx;                  // +0x00
        SimpleArray<Matrix3x4> mNodeMtx; // +0x30: one matrix per node (ModelBase::CreateNodeBuffers)
        Color mColor;                    // +0x38
        int mLodNo;                      // +0x48
    };

    ModelBase(unsigned int attributes = 9);  // the default argument is seen at 0x803165E4, which constructs an array
    virtual ~ModelBase();                          // slot 0, 0x8008A76C
    virtual int GetRenderType() { return 0; }      // slot 1, 0x80099F68
    virtual void Render(RenderManager* render);      // slot 2, 0x8008E304
    // slot 3, 0x8008FA24
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box);
    virtual void Prerender(RenderManager* render);   // slot 4, 0x8008D6C0
    virtual void VFunc05();                        // slot 5, 0x800902BC
    // slot 6, 0x8008B96C: returns 0; Model: is a motion loading, name descriptive
    virtual int IsLoadingMotion();
    // slot 7, 0x8008B974: empty; Model: allocates motion buffers, name descriptive
    virtual void CreateMotionBuffers();

    // The two versions of GetNodeMatrix for the CRC of a name, like the two for the name itself (0x800132EC and
    // 0x803FAE38). Weak at 0x80551D94.
    Matrix3x4* GetNodeMatrixByCrc(unsigned int nodeId) {
        return mPose.GetNodeMatrix(GetNodeNoByCrc(nodeId, 0));
    }

    // Out of line at 0x80012C3C, the name is descriptive.
    const Matrix3x4* GetNodeMatrixByCrc(unsigned int nodeId) const {
        return mPose.GetNodeMatrix(GetNodeNoByCrc(nodeId, 0));
    }

    void SetTreeHandle(AABBTree::Handle handle) { mTreeHandle = handle; }  // inlined in 0x8049C688, name descriptive

    void LoadRequest(const char* name, const char* material);  // 0x8008AD4C
    const char* GetName() const;         // 0x8008B130: the name of the loaded file, that of mLod[0].mHandle
    unsigned int GetNameCrc() const;     // 0x8008B138, name descriptive
    // Calculates the node matrices from the motion buffer, which may be null. The callback is called
    // for every node when its matrix is written.
    void CalcMatrixStack(const MotionBuffer* buffer, NodeCallback callback);  // 0x800902C0
    int IsLoading();                                        // 0x8008B140
    int GetNodeNoByName(const char* name, int lodNo) const;  // 0x80092814, -1 if there is none
    void LoadTextures();  // inlined in ModelBase::LoadTexturesOrSkip, the name is descriptive
    int GetNodeNoByCrc(unsigned int crc, int lodNo) const;   // 0x800928B0, name descriptive: the same by CRC
    void SetNodeVisible(const char* name, int visible);      // 0x8009373C
    void SetNodeVisibleCrc(unsigned int crc, int visible);   // 0x800937E8, name descriptive: the same by CRC
    void ClearNodeVisible(const char* name);                 // 0x80093B88: makes the node visible again
    void ClearNodeVisibleCrc(unsigned int crc);              // 0x80093C20, name descriptive: the same by CRC
    int GetNodeVisible(const char* name) const;              // 0x80093C8C: 1 if there is no such node
    int GetNodeVisibleCrc(unsigned int crc) const;           // 0x80093D28, name descriptive: the same by CRC
    void SetMaterialVisible(const char* name, int visible);  // 0x80093D98
    void SetMaterialVisibleCrc(unsigned int crc, int visible);  // 0x80093E30, name descriptive: the same by CRC
    void SetMaterialVisibleAll(int visible);                 // 0x80093EEC, name descriptive
    // 0x8009290C, name descriptive: index of the material, -1 if there is none
    int GetMaterialNoByCrc(unsigned int crc) const;
    void AddCallbackNode(const char* nodeName);  // 0x80091CFC, name descriptive: the callback is called for this node
    // Weak at 0x800F29D0. The name is descriptive.
    void SetNodeCallback(NodeCallback callback) { mNodeCallback = callback; }
    // Material whose name has this CRC in mMaterialSet, null if there is none. The name is descriptive.
    Material* FindMaterial(const char* name) const;  // 0x80092954
    // The same by CRC.
    Material* FindMaterialByCrc(unsigned int crc) const;    // 0x800929C0, name descriptive
    int IsMaterialVisible(unsigned int crc) const;          // 0x80093E90
    ModelChunk* GetChunk() const { return mLod[0].mChunk; }  // 0x8000DD04, name descriptive
    int GetNodeNum() const { return mLod[0].mChunk->mNodeCount; }  // inlined in 0x804003E0; the name is descriptive
    // Adds a level of detail that is used from this distance on.
    void AddLod(const char* name, const char* material, float distance);  // 0x80092F1C, name descriptive
    // Uses this scene instead of the RenderManager's. Inlined in 0x803ED9B0, for example; the name is descriptive.
    void SetScene(Scene* scene) {
        mAttributes |= 0x10000;
        mScene = scene;
    }
    // The scene it is drawn in. Inlined in 0x80565F38 and 0x80147240, for example; the name is descriptive.
    Scene* GetScene() const;  // the body is in atn/RenderManager.h
    void SetPixelMode(int pixelMode);  // 0x80094BD8, name descriptive: changes the materials, Material::MODE_

    // One node, a part of the tree or all nodes with the same parent: 0x8009385C, 0x80093A1C. Names
    // descriptive.
    void SetNodeTreeVisibleCrc(unsigned int crc, int visible, int children, int siblings);
    void SetNodeTreeVisible(int nodeNo, int visible, int children, int siblings);  // 0x80093A1C, name descriptive
    // 0x80093F1C
    void SetNodeVariation(const char* name, const Vector3& translation, const Vector3& rotation, const Vector3& scale,
                          unsigned int flags);
    // 0x80093F58, name descriptive: adds it or replaces the one of the node
    void AddNodeVariation(const ModelNodeVariation& variation);
    // 0x80094420, name descriptive: replaces all
    void SetNodeVariations(const SimpleVector<ModelNodeVariation>& variations);
    // 0x80094778, name descriptive: removes the one of the node
    void ClearNodeVariation(const char* name);
    void ClearNodeVariationAll();                              // only inlined in ModelBase::SetNodeVariations
    const ModelNodeVariation* GetNodeVariation(const char* name) const;  // 0x800948F0: null if there is none
    // 0x80094958, name descriptive: colors of all materials with this name
    void SetMaterialColor(const char* name, const Color& matColor, const Color& specColor, const Color& ambColor);
    Material* GetMaterialVariation(const char* name) const;    // 0x80094B6C

    void ReleaseFiles();                                       // 0x8008AA90, name descriptive: frees everything
    // 0x8008B978, name descriptive: loads the textures unless they are skipped
    void LoadTexturesOrSkip(int skipTextures);
    void CreateMaterials();                                    // 0x8008BD10, name descriptive: creates the materials
    // 0x8008C62C, name descriptive: assigns the materials of a level of detail
    void AssignLodMaterials(int lodNo);
    void SetCurrentMaterialSet(ModelMaterialSet* set);         // 0x8008C828, name descriptive: sets mCurrentMaterialSet
    // 0x8008C850, name descriptive: sets the attributes for the materials
    void SetMaterialAttributes(const ModelMaterialSet* set);
    // 0x8008C950, name descriptive: creates the buffers for the nodes
    void CreateNodeBuffers();
    // 0x8008D78C, name descriptive: is it visible for the camera
    void UpdateVisible(RenderManager* render);
    // The tests of UpdateVisible with the view volume of the game or with that of what is drawn. Not in the game.
    bool TestVisible(RenderManager* render, const Frustum& frustum);
    void DrawMeshes(RenderManager* render);                    // 0x8008E818, name descriptive
    // 0x8008EEDC, name descriptive: adds the visible nodes to the box
    void AddVisibleNodes(const NodeChunk* node, const Matrix3x4* matrix, const Frustum* frustum, AABB* box);
    void MoveNodeMatrices(const Matrix3x4& matrix);  // 0x8009076C, name descriptive: moves all node matrices
    // 0x80091684, name descriptive: calculates mDrawMtx
    void CalcDrawMatrices(const Matrix3x4& view, const int* remap);
    void UpdateDrawMatrices(const Matrix3x4& view);  // 0x80091A90, name descriptive: the same if the view has changed
    // 0x80091C10, name descriptive: copies the node matrices
    void CopyNodeMatrices(const ModelBase& model, const int* nodes, int identity);
    void AddCallbackNodeByCrc(unsigned int crc);               // 0x800920B8, name descriptive: the same by CRC
    // 0x80092A00, name descriptive: sets mReflectivity of all materials
    void SetReflectivity(float rate);
    // 0x80092A4C, name descriptive: selects the level of detail
    void UpdateLod();
    // 0x80092EC8, name descriptive: loads the model for the shadow
    void LoadShadowModel(const char* name);
    // 0x80092F90, name descriptive: removes all but the first level of detail
    void ReleaseLods();
    // 0x80093014, name descriptive: loads the levels of detail again
    void ReloadLods(int keepFirst);
    // 0x8009303C, name descriptive: takes over the loaded files
    void InitLods();
    // 0x80093158, name descriptive: builds the node remap table
    void CreateNodeRemap(Lod* lod);
    // 0x80094D88, name descriptive: changes the materials
    void SetMaterialState(int mode, int noLight, int noFog, int noDepthTest, int noDepthWrite);
    // 0x80094E2C, name descriptive: sets mBrightness of all materials
    void SetBrightness(int brightness);
    void SetTextureTrans(float u, float v);                    // 0x80094F14, name descriptive: for all materials
    // The next four are removed by the linker, see Model.cpp.
    ModelMaterialSet* CreateOutlineMaterialSet(const char* shaderName) const;
    void SetOutline(const Color& color);
    void AddAttributesToMindows(MindowsFolder* parent);  // name from LastWorld_tools.rso
    void GetTextureNames(std::vector<std::string>& names) const;
    Sphere GetBoundSphere() const;                             // 0x80094F98, name descriptive
    const Pose& GetPose() const { return mPose; }              // 0x800952F8, name descriptive
    Pose& GetPose() { return mPose; }                          // 0x8008D784, name descriptive
    AABB GetBoundBox() const;                                  // 0x80095300, name descriptive
    // 0x800954DC, name descriptive: texture that is projected onto the materials
    void SetProjectedTexture(Texture* texture, Vector2 position, float scale);
    // 0x80095750, name descriptive: adds a texture
    void AddTextureOverride(const char* name, ITextureCompositor* compositor);
    // 0x80095B08, name descriptive: texture from mTextureOverrides
    Texture* FindTextureOverride(const std::string& name);
    void UpdateMaterialAnimations();                           // 0x80095CD0, name descriptive: animates the materials
    // 0x80095D44, name descriptive: nodes that the bounding sphere belongs to
    void SetBoundNodes(int nodeNo0, int nodeNo1);
    void SetTextureProjectEffect(TextureProjectEffect& data);  // 0x80095F10, name descriptive: sets mProjectEffect

    bool TestAttribute(ATTRIBUTE_FLAG flag) const { return (mAttributes & flag) == flag; }
    // Two weak functions, names descriptive.
    void SetAttribute(unsigned int flags) { mAttributes |= flags; }     // 0x804A893C
    void ClearAttribute(ATTRIBUTE_FLAG flags) { mAttributes &= ~flags; }  // 0x802D8540
    // Matrix that the bounding sphere and the bounding box belong to. Both are inlined in ModelBase::GetBoundSphere,
    // whose stack shows that one function is between it and the calculation; the names are descriptive.
    Matrix3x4 CalcBoundMatrix() const;
    Matrix3x4 GetBoundMatrix() const;
    Matrix3x4 GetSkinMatrix(int nodeNo);  // removed by the linker, see Model.cpp
    void CopyNodeMatrices(const ModelBase& model);  // removed by the linker, see Model.cpp

    // Inlined in ModelBase::DrawRegister and UpdateVisible; the names are descriptive.
    bool HasMotions() const { return !TestAttribute(ATTRIBUTE_NO_MOTION); }  // inlined in ModelBase::UpdateVisible
    const OccluderChunk* GetOccluder() const { return mLod[0].mHandle.GetOccluder(); }
    const OccluderTree* GetOccluderTree() const { return mLod[0].mHandle.GetOccluderTree(); }
    bool IsOccluder() const { return (mAttributes & ATTRIBUTE_OCCLUDER) == ATTRIBUTE_OCCLUDER || GetOccluder(); }
    bool IsAnyOccluder() const { return IsOccluder() || GetOccluderTree(); }
    void RenderVisible(RenderManager* render);  // inlined in Render, the name is descriptive
    // Bounding sphere of the model for the shadow. Inlined in ModelBase::UpdateVisible and IsShadowVisible;
    // the name is descriptive.
    Sphere GetShadowSphere() const {
        Sphere sphere;
        sphere.mCenter = (mShadowLod.mChunk->GetMax() + mShadowLod.mChunk->GetMin()) * 0.5f;
        sphere.mRadius = 0.5f * (mShadowLod.mChunk->GetMax() - mShadowLod.mChunk->GetMin()).GetLength();
        Matrix3x4 matrix = GetBoundMatrix();
        sphere.mCenter = matrix * sphere.mCenter;
        return sphere;
    }
    bool IsSceneAutomatic() const { return !TestAttribute(ATTRIBUTE_OWN_SCENE); }
    unsigned int GetAttributes() const { return mAttributes; }  // inlined in 0x8009E6EC, the name is descriptive
    bool HasReflection() const { return TestAttribute(ATTRIBUTE_REFLECT) || TestAttribute(ATTRIBUTE_REFRACT); }
    bool IsReflectionEnabled() const {
        return GetScene()->mReflect != 0 || (mAttributes & ATTRIBUTE_FORCE_REFLECT) == ATTRIBUTE_FORCE_REFLECT;
    }
    bool IsReflected() const {
        bool reflected = false;
        if (HasReflection() && IsReflectionEnabled()) {
            reflected = true;
        }
        return reflected;
    }
    // 0x80096218, name descriptive: adds the CRC of every file of the model
    void GetFileCrcs(SimpleVector<unsigned int>& files,
                     SimpleVector<CompositeIntensityTintMulti::Result*>& textures) const;
    // 0x801368A8, name descriptive: inlined there
    void CreateTextureProjectEffect() { mProjectEffect.reset(new (MEMORY_TAG_6, "", "", 0) TextureProjectEffect); }
    void DrawRegister();                                    // 0x8008CD60: queues the model in the RenderManager

    // Weak at 0x803FAE38; the name is descriptive. Null if the model has no such node.
    const Matrix3x4* GetNodeMatrix(const char* name) const {
        return mPose.GetNodeMatrix(GetNodeNoByName(name, 0));
    }
    // Non-const overload, weak at 0x800132EC.
    Matrix3x4* GetNodeMatrix(const char* name) {
        return mPose.GetNodeMatrix(GetNodeNoByName(name, 0));
    }

    // The same by number, inlined in CharaTask::UpdateCollision.
    const Matrix3x4* GetNodeMatrix(int nodeNo) const { return nodeNo < 0 ? 0 : &mPose.mNodeMtx[nodeNo]; }
    // Non-const overload, inlined in gmk::Chain::CalcNodeMatrices.
    Matrix3x4* GetNodeMatrix(int nodeNo) { return mPose.GetNodeMatrix(nodeNo); }

    // Is another level of detail or the model for the shadow loading. Inlined in 0x8008B140, the name is descriptive.
    int IsLodLoading() {
        int loading = 0;
        for (int i = 1; i < mLodNum; i++) {
            if (mLod[i].mHandle.IsLoading()) {
                loading = 1;
            }
        }
        if (mHasShadowLod) {
            int shadowLoading = mShadowLod.mHandle.IsLoading();
            loading = loading || shadowLoading;
            if (!shadowLoading && mShadowLod.mHandle.GetState() == LoadHandle::STATE_ERROR) {
                mHasShadowLod = 0;
            }
        }
        return loading;
    }
    int GetLodNum() const { return mLodNum; }                // inlined in 0x803FEC54, the name is descriptive
    int GetLodNo() const { return mPose.mLodNo; }            // inlined in CharaTask::Update, the name is descriptive
    float GetBoundScale() const { return mBoundScale; }    // inlined in 0x8009EE30, the name is descriptive
    // Inlined in PlayersFrameBuffer::Restore, the name is descriptive.
    void SetLodNo(int lodNo) {
        mSavedLodNo = mPose.mLodNo;
        mPose.mLodNo = lodNo;
    }
    int HasShadowLod() const { return mHasShadowLod; }  // inlined in CharaTask::Update
    const Matrix3x4& GetMatrix() const { return mPose.mMtx; }  // weak at 0x80266154, name descriptive
    const Color& GetColor() const { return mPose.mColor; }     // weak at 0x80417F14, name descriptive
    void SetColor(const Color& color) { mPose.mColor = color; }  // weak at 0x80417F1C, name descriptive
    void SetScale(float scale) { mScale = scale; }  // the name is descriptive, inlined in ModelBase::SetMatrix
    // Sets the matrix and the scale that belongs to it.
    // Weak at 0x80316E38, name descriptive, inlined in about 60 functions.
    void SetMatrix(const Matrix3x4& matrix) {
        mPose.mMtx = matrix;
        Vector3 scale = GetScale(matrix);
        SetScale(MAX(scale.x, MAX(scale.y, scale.z)));
    }

    // Takes the matrix of another model, like CopyNodeMatrices() takes those of the nodes. Name and body are inferred:
    // inlined in Protector::UpdateModel, which keeps the address of the matrix only if the model is read twice. Also in
    // 0x801CC4F4 and 0x800F3EF4.
    void CopyMatrix(const ModelBase& model) {
        mPose.mMtx = model.GetMatrix();
        Vector3 scale = GetScale(model.GetMatrix());
        SetScale(MAX(scale.x, MAX(scale.y, scale.z)));
    }

    bool HasTransparent() const { return (mAttributes & 0x10) == 0x10; }  // 0x804ABF08, name descriptive
    const ModelMaterialSet& GetMaterialSet() const { return mMaterialSet; }  // 0x804AC3C8

    // Inlined in CharaTask::Update, LastCocoonEgg::UpdateIvyModel and UpdateMove; the name is descriptive.
    void ResetLodNo() {
        mSavedLodNo = mPose.mLodNo;
        mPose.mLodNo = 0;
    }

    unsigned int mAttributes;             // +0x004: ATTRIBUTE_FLAG bits
    Pose mPose;                           // +0x008
    float mScale;                         // +0x054: 1
    Matrix3x4* mDrawMtx;                  // +0x058: 0x20-aligned buffer (ModelBase::CreateNodeBuffers)
    int mCacheLodNo;                      // +0x05C: LOD number the cached data belongs to
    Matrix3x4 mCacheView;                 // +0x060
    Matrix3x4* mInverseBind;              // +0x090: returned by LH_Model::GetInverseBind(&mLod[0])
    int mUnk094;                          // +0x094: 6, only set by the constructor
    float mPriority;                      // +0x098: 0
    Vector3 mBoundCenter;                 // +0x09C
    float mBoundRadius;                   // +0x0A8
    float mBoundScale;                    // +0x0AC: 1
    int mBoundNodeNo;                     // +0x0B0: node number, -1 if none
    int mBoundNodeNo2;                    // +0x0B4: node number, -1 if none
    NodeCallback mNodeCallback;           // +0x0B8
    SimpleVector<unsigned int> mCallbackNodes;  // +0x0CC: node numbers, sorted
    SimpleVector<ModelNodeVariation> mNodeVariations; // +0x0D8
    SimpleArray<short> mNodeVariationNo;  // +0x0E4: node number -> index in mNodeVariations, -1 if none
    SimpleArray<bool> mNodeVisible;       // +0x0EC
    SimpleArray<bool> mMaterialVisible;   // +0x0F4
    LH_Material mMaterialHandle;          // +0x0FC
    ModelMaterialSet mMaterialSet;        // +0x104
    int mUnk134;                          // +0x134: 0, only set by the constructor
    ModelMaterialSet* mCurrentMaterialSet; // +0x138: replaces mMaterialSet if set (ModelBase::SetCurrentMaterialSet)
    SimpleArray<ShaderLod*> mShaderLods;  // +0x13C
    SimpleArray<ShaderLod*> mUsedShaderLods;  // +0x144: one per material, counted references
    Color mOutlineColor;                  // +0x14C: (1, 1, 0, 1)
    ModelMaterialSet* mOutlineMaterialSet;  // +0x15C: owned
    ModelMaterialSet* mOutlineColorMaterialSet;  // +0x160: owned
    Lod mLod[4];                          // +0x164
    Lod mShadowLod;                       // +0x1C4
    Scene* mScene;                        // +0x1DC: the RenderManager's scene is used if null
    CoverageMap* mLightCoverage;          // +0x1E0: 0, result of Scene::GetCoverageMap (Protector::DrawModel)
    SimpleVector<TextureOverride*> mTextureOverrides; // +0x1E4
    SwapParamPack mSwapParamPack;         // +0x1F0
    AABBTree::Handle mTreeHandle;         // +0x200: node in the tree of the map, tells whether the model is visible
    boost::scoped_ptr<TextureProjectEffect> mProjectEffect;  // +0x208
    signed int mLoadStep : 8;             // +0x20C: 8 once loaded; LoadStep in the RSO
    signed int mLodNum : 8;               // +0x20D: 1
    signed int mSavedLodNo : 8;           // +0x20E: 0, keeps mLodNo (0x80454F08)
    signed int mOnlyOpNodes : 1;          // +0x20F: 0; only the nodes with an operation are calculated
    signed int mIsVisible : 1;            // +0x20F: visible, set
    // Not in the game: visible, or only behind its far plane with the setting "draw_distance". The game asks mIsVisible.
    signed int mIsDrawn : 1;
    signed int mHasShadowLod : 1;         //         clear
    signed int mUseShadowLod : 1;         //         clear
    signed int mSkipTextures : 1;         //         argument of ModelBase::LoadTexturesOrSkip
    signed int mReloadTextures : 1;       //         clear
    signed int mKeepFirstLod : 1;         //         argument of ModelBase::ReloadLods
    unsigned int mHasMaterialAnimation : 1;  //         some material has a non-zero byte at +0x4B
    MindowsScopePtr mMindows;             // +0x210
};

}  // namespace atn

#include "atn/RenderManager.h"  // needs the class above

#endif  // ATN_MODELBASE_H
