#pragma once
#ifndef ATN_MODELINSTANCE_H
#define ATN_MODELINSTANCE_H

#include "atn/AABB.h"
#include "atn/IRender.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "atn/Sphere.h"
#include "atn/Vector2.h"

namespace atn {

class Texture;

// Shared model of all instances of one file, sizeof 0x22C (allocated in ModelInstanceEntry::GetEntry).
// The class name is in LastWorld_tools.rso, whose debug symbols have it as the first type of ModelInstance.
// Member names without a source in their comment are descriptive.
class ModelInstanceEntry {
public:
    explicit ModelInstanceEntry(const char* name);

    // The entry of this file, a new one if there is none.
    static ModelInstanceEntry* GetEntry(const char* name);  // 0x8009F788, name descriptive
    // Frees the entries that are not used any more and moves the others on.
    static void UpdateInstances();  // 0x8009FE24
    int IsLoading();            // 0x8009FFCC, name descriptive: 1 while the list file or the model is loading
    void ReadListFile();        // 0x800A005C, name descriptive: reads the list file and requests the files of the model

    // The constructor of ModelInstance shows an inlined call here; the name is descriptive.
    void AddRef() { mRefCount++; }
    // The destructor of ModelInstance shows an inlined call here; the name is descriptive.
    void Release() { mRefCount--; }

    LH_Binary mHandle;      // +0x000
    int mIsProcessed;       // +0x008: set once mHandle has been processed (ModelInstanceEntry::IsLoading)
    int mIsLoaded;          // +0x00C: set once the model has finished loading (ModelInstanceEntry::IsLoading)
    ModelBase mModel;       // +0x010
    unsigned int mNameCrc;  // +0x224
    int mRefCount;          // +0x228
};

// One placement of a shared model, sizeof 0x88 (allocated in gmk::Leaf::ParseFile).
// Vtable 0x80778958, constructor 0x8009E5A0.
// Member names without a source in their comment are descriptive.
class ModelInstance : public IRender {
public:
    // Visibility per group of layers, tested against RenderManager::mLayerNo in Render.
    // The constructor clears the whole byte.
    union Flag {
        unsigned char mAll;
        struct {
            unsigned char mInView : 1;  // LAYER_3D_OBJECT and LAYER_3D_ALPHA. The names of the three are descriptive.
            unsigned char mIsOccluder : 1;  // LAYER_OCCLUSION_CPU, only cleared
            unsigned char mReflectionInView : 1;  // LAYER_REFLECT
            // As mInView before Prerender looks for what hides it, which it does for each of several pictures: those in
            // between of the frame rate and both halves of a split screen
            unsigned char mIsInAnyView : 1;
            unsigned char mRest : 4;
        };
    };

    explicit ModelInstance(ModelInstanceEntry* entry);  // 0x8009E5A0

    void SetMatrix(const Matrix3x4& matrix);  // 0x8009EE30, name descriptive: sets the matrix and the world bounds

    void UpdateLod();                           // 0x8009EB20, name descriptive: selects the level of detail
    // 0x8009E6EC, name descriptive: queues it in the RenderManager; the argument is not read
    void AddRender(int drawFlag);

    ModelBase* GetModel() const { return &mEntry->mModel; }  // inlined in SetMatrix, the name is descriptive

    // Parts of Render, inlined there: BeginRender lends the matrix, the level of detail, the scene and the attributes
    // of the instance to the shared model, EndRender takes them back. The names are descriptive.
    void BeginRender(ModelBase* pModel);
    void EndRender(ModelBase* pModel);
    void RenderModel(ModelBase* pModel, RenderManager* render);
    // The callbacks of the SwapParamPack that BeginRender gives to the shared model.
    // 0x8009F444, name descriptive: calls 0x8009F4AC
    static void OnBeginSwap(ModelInstance* pInstance, ModelBase* pModel);
    // 0x8009F448, name descriptive: restores the node matrices
    static void OnEndSwap(ModelInstance* pInstance, ModelBase* pModel);
    // 0x8009F4AC, name descriptive: saves the node matrices, sets those of the instance
    void SwapNodeMatrices(ModelBase* pModel);
    // Copies the saved node matrices back to the model; inlined in ModelInstance::OnEndSwap. The name is descriptive.
    void RestoreNodeMatrices(ModelBase* pModel);

    // Inlined in ModelInstance::AddRender and Render; the name is descriptive.
    void PushScene(ModelBase& model) {
        Scene* scene = mScene;
        mPrevScene = model.GetScene();
        if (scene == 0) {
            scene = RenderManager::instance_->FindScene(mSphere);
            mScene = scene;
        }
        model.mScene = scene;
    }

    // Weak at 0x80498F14: the part of the light map that belongs to the object; the name is descriptive.
    void SetLightMapRect(const Vector2& offset, float scale) {
        mLightMapScale = scale;
        mLightMapOffset.x = -1.0f * offset.x / mLightMapScale;
        mLightMapOffset.y = 1.0f - (offset.y + scale) / mLightMapScale;
    }

    virtual ~ModelInstance();
    virtual int GetRenderType();
    virtual void Render(RenderManager* render);
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box);
    virtual void Prerender(RenderManager* render);
    virtual void VFunc05();

    ModelInstanceEntry* mEntry;  // +0x04
    Sphere mSphere;              // +0x08: world bounding sphere
    AABB mAABB;                  // +0x18: world bounding box
    Matrix3x4 mMtx;              // +0x30
    int mLodNo;                  // +0x60
    Scene* mScene;               // +0x64: found from mSphere on first use
    Scene* mPrevScene;           // +0x68: scene of the shared model, put back after Render
    int mAttributes;             // +0x6C: added to the shared model's attributes during Render
    float mLightMapScale;        // +0x70: 1
    Vector2 mLightMapOffset;     // +0x74
    Texture* mLightMap;          // +0x7C: if set, mLightMapScale and mLightMapOffset are applied (SwapNodeMatrices)
    const Matrix3x4* mNodeMtx;   // +0x80: node matrices of its own, null if it uses those of the model
    Flag mFlag;                  // +0x84
};

}  // namespace atn

#endif  // ATN_MODELINSTANCE_H
