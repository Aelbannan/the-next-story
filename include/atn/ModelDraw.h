#pragma once
#ifndef ATN_MODELDRAW_H
#define ATN_MODELDRAW_H

#include "atn/Color.h"
#include "atn/LightList.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "atn/RenderManager.h"
#include "atn/SimpleArray.h"
#include "atn/Sphere.h"

namespace atn {

class LH_Model;
class Material;
class ModelChunk;
class ModelMaterialSet;
class NodeChunk;
class Scene;

// Everything that ModelDraw::Draw needs to draw a model, sizeof 0x9C. The class name is descriptive.
// Member names without a source in their comment are descriptive.
class ModelDraw {
public:
    // 0x8009E1E4
    ModelDraw(const LH_Model* model, const Matrix3x4* matrix, const Matrix3x4* drawMtx, const Matrix3x4* nodeMtx,
              const Color* color, const ModelMaterialSet* materialSet, const SimpleArray<int>* materialNo,
              Sphere sphere, const int* remap, unsigned int attributes, Scene* scene,
              const TextureProjectEffect* projection, ModelBase::SwapParamPack swapParamPack);
    void Draw();  // 0x8009B93C, name descriptive
    // 0x8009D58C, name descriptive: draws one mesh or puts it into the queue of the RenderManager
    void DrawMesh(const NodeChunk* node, const NodeDisplayList* displayList, int hasShadow);
    void DrawNodes(const NodeChunk* node);  // 0x8009E448, name descriptive: draws the visible nodes

    // Inlined in ModelBase::DrawMeshes, which evaluates the arguments from the last to the first;
    // the names are descriptive.
    void SetNodeVisible(const bool* nodeVisible, int value) {
        mNodeVisible = nodeVisible;
        mOnlyOpNodes = value;
    }
    void SetMeshNodes(const short* values, unsigned int count) {
        mMeshNodes = values;
        mMeshNodeNum = count;
    }
    bool TestAttribute(ModelBase::ATTRIBUTE_FLAG flag) const { return (mAttributes & flag) == flag; }

    int mMode;                             // +0x00: -1, or depends on the layer
    int mAttributes;                       // +0x04: ModelBase::ATTRIBUTE_FLAG
    const LH_Model* mModel;                // +0x08
    const ModelChunk* mChunk;              // +0x0C: content of mModel
    const Matrix3x4* mMtx;                 // +0x10
    const Matrix3x4* mDrawMtx;             // +0x14: matrices of the meshes
    const Matrix3x4* mNodeMtx;             // +0x18
    const Color* mColor;                   // +0x1C
    const ModelMaterialSet* mMaterialSet;  // +0x20
    const SimpleArray<int>* mMaterialNo;   // +0x24: number in mMaterialSet for each material of the file
    int mUnk28;                            // +0x28: 1 for small models and those with a shadow; never read
    float mMaxScale;                       // +0x2C: largest scale of mMtx
    Sphere mSphere;                        // +0x30: bounding sphere
    const int* mRemap;                     // +0x40: number of the nodes in LOD 0
    const bool* mNodeVisible;              // +0x44
    int mOnlyOpNodes;                      // +0x48: draws only the nodes whose names begin with "op_"
    const bool* mMaterialVisible;          // +0x4C
    const short* mMeshNodes;               // +0x50: numbers of the nodes that have meshes
    unsigned int mMeshNodeNum;             // +0x54: number of elements of mMeshNodes
    int mIsShadowLod;                      // +0x58
    CoverageMap* mLightCoverage;           // +0x5C: texture of a light that replaces the one of the scene
    NearLights mLights;                    // +0x60
    Scene* mScene;                         // +0x84
    ModelBase::SwapParamPack mSwapParamPack;  // +0x88
    const TextureProjectEffect* mProjection;  // +0x98
};

// 0x8009BF3C, name descriptive: sets the colors, the textures and the pixel engine.
// Without a material it only forgets the last one.
void SetMaterial(const MeshChunk* mesh, const Material* material, const Scene* scene, const Color& color);
// 0x8009DE60, name descriptive: draws a command; the distance to the camera is needed for the shadow.
void DrawMeshCommand(const DeferredMeshCommand* command, float distance);

}  // namespace atn

#endif  // ATN_MODELDRAW_H
