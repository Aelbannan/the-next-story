#ifndef ATN_LH_MODEL_H
#define ATN_LH_MODEL_H

#include "atn/LoadHandle.h"
#include "atn/LoadCore.h"

namespace atn {

class Matrix3x4;
class ModelChunk;
class OccluderChunk;
class OccluderTree;
class VertexDescriptor;
struct StreamArrayDesc;

class LH_Model : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    ModelChunk* GetChunk() const;  // 0x80475DF8, name descriptive
    // Members of LoadModel, null if there is no file. The names are descriptive.
    Matrix3x4* GetInverseBind() const;  // 0x80476130, name descriptive: matrices from the model to each node (+0x6C)
    const StreamArrayDesc* GetStreamArrays(int meshNo) const;  // 0x8047614C, name descriptive: arrays of a mesh (+0x88)
    // 0x80476170, name descriptive: vertex format of a mesh, from +0x80
    const VertexDescriptor* GetVertexDescriptor(int meshNo) const;
    short* GetMeshNodes() const;  // 0x804761CC, name descriptive: the elements of LoadModel::mMeshNodes (+0x74)
    const OccluderChunk* GetOccluder() const;  // 0x80476194, name descriptive: +0x60
    const OccluderTree* GetOccluderTree() const;  // 0x804761B0, name descriptive: +0x64
    unsigned int GetMeshNodeNum() const;  // 0x804761E8, name descriptive: their number (+0x70)
    int HasColors() const;           // 0x80476204, name descriptive: has a mesh vertex colors (+0x78)
};

} // namespace atn

#endif // ATN_LH_MODEL_H
