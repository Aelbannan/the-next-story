#ifndef ATN_LOADMODEL_H
#define ATN_LOADMODEL_H

#include "atn/LoadCore.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelChunk.h"
#include "atn/SimpleArray.h"

namespace atn {

class OccluderChunk;
class OccluderTree;

// Member names without a source in their comment are descriptive.
class LoadModel : public LoadCore {
public:
    // Arrays of one mesh, sizeof 0x144 (0x8047614C): one for each attribute and the end. The name is descriptive.
    struct MeshArrays {
        StreamArrayDesc mArrays[27];
    };

    explicit LoadModel(const char* name)
        : LoadCore(name), mChunk(0), mOccluderChunk(0), mOccluderTree(0), mHasColors(0) {}
    virtual ~LoadModel();
    virtual void Setup();
    void SetupMeshes(ModelChunk* chunk);  // 0x80474F0C, name descriptive: prepares the meshes

    ModelChunk* mChunk;                  // +0x5C
    OccluderChunk* mOccluderChunk;       // +0x60: used by LayerOcclusionCPU (0x800B3CC8)
    OccluderTree* mOccluderTree;         // +0x64
    SimpleArray<Matrix3x4> mInverseBind;  // +0x68: from the model to each node
    SimpleArray<short> mMeshNodes;        // +0x70: numbers of the nodes with a mesh
    int mHasColors;                      // +0x78, a mesh has vertex colors
    SimpleArray<int> mDescriptorNos;      // +0x7C: for each mesh, released in the GraphicsDevice (0x80076F88)
    SimpleArray<MeshArrays> mStreamArrays;  // +0x84: for each mesh
};

} // namespace atn

#endif // ATN_LOADMODEL_H
