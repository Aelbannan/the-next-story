#ifndef ATN_CHUNKFILE_H
#define ATN_CHUNKFILE_H

#include "atn/ChunkHeader.h"
#include "atn/OccluderChunk.h"
#include "boost/function.h"

namespace atn {

class MaterialChunk;
class ModelChunk;
class AnimationChunk;
class NodeChunk;
struct AmbientLightChunk;
struct CameraChunk;
struct DisplayListChunk;
struct LightChunk;
struct LocatorNode;
struct LocatorFile;
struct MatrixChunk;
struct MeshChunk;
struct AnimationNodeChunk;
struct PrimitiveChunk;
struct SceneChunk;
struct SubMeshChunk;
struct TextureChunk;
struct TextureMapChunk;
struct UserDataChunk;

// Turns the offsets in a loaded file into pointers, sizeof 4. The class name is descriptive.
class ChunkFile {
public:
    // Gets the user argument, the header of a section and its data.
    typedef boost::function<void(void*, const ChunkHeader*, void*)> Callback;

    ChunkFile();                                                                    // 0x804714A4
    void Fix(char* buffer, unsigned int size, Callback callback, void* arg);  // 0x804714B0, name descriptive

private:
    // Pointer for an offset in the file. The names of the four functions are descriptive.
    char* GetText(int offset) const { return offset == 0 ? 0 : mBuffer + offset; }
    char* GetData(int offset) const {
        if (offset == 0) {
            return 0;
        }
        int rest = (uintptr_t)(mBuffer + offset) % 4;
        if (rest != 0) {
            offset += 4 - rest;
        }
        return mBuffer + offset;
    }
    // TODO(M1): both read an offset out of a pointer field and write the pointer back. The field has 32 bits in the
    // file, so with real files every field that goes through them needs tns::OffsetPtr or a copy of the section in a
    // type of the host: all of ChunkFile.cpp and ChunkFileRelocate.cpp, also arrays of pointers (ModelChunk::mNodes).
    // For a text and for the elements of a LocatorNode, which are not aligned.
    template <class T>
    T* FixUnaligned(T* pointer) const {
        return (T*)GetText((int)(intptr_t)pointer);
    }
    template <class T>
    T* FixPointer(T* pointer) const {
        return (T*)GetData((int)(intptr_t)pointer);
    }

    // One for each kind of section that has more than a few pointers.
    void FixAnimationNode(const ChunkHeader* header, AnimationNodeChunk* node);  // 0x804707D4, name descriptive: 'anmn'
    void FixScene(const ChunkHeader* header, SceneChunk* scene);         // 0x804708AC, name descriptive: 'scen'
    // 0x80470A54, name descriptive: 'loct' and 'locs'
    void FixLocatorFile(const ChunkHeader* header, LocatorFile* file);
    void FixOccluderTree(const ChunkHeader* header, OccluderTree* tree);  // 0x80470C20, name descriptive: 'occt'
    void FixModel(const ChunkHeader* header, ModelChunk* model);         // 0x80470CC0, name descriptive: 'modl'
    void FixMatrices(const ChunkHeader* header, MatrixChunk* matrices);  // 0x80470FA4, name descriptive: 'mtrx'
    void FixMesh(const ChunkHeader* header, MeshChunk* mesh);            // 0x80471078, name descriptive: 'mesh'
    void FixUserData(const ChunkHeader* header, UserDataChunk* data);    // 0x804711B0, name descriptive: 'data'
    void FixMaterial(const ChunkHeader* header, MaterialChunk* material);  // 0x8047123C, name descriptive: 'matr'
    // 0x804716B8, name descriptive: any section, returns the next one
    char* FixSection(const ChunkHeader* header, char* data);

    void FixLocator(LocatorNode* locator) const;  // inlined in ChunkFile::FixLocatorFile, the name is descriptive
    // Inlined in ChunkFile::FixSection. The names are descriptive.
    void FixStream(StreamChunk* stream);
    void FixStreamDescriptor(StreamDescriptorChunk* descriptor);
    void FixSubMesh(SubMeshChunk* mesh);
    void FixPrimitive(PrimitiveChunk* primitive);
    void FixNode(NodeChunk* node);
    void FixTextureMap(TextureMapChunk* map);
    void FixDisplayList(DisplayListChunk* list);
    void FixAnimation(AnimationChunk* motion);
    void FixCamera(CameraChunk* camera);
    void FixAmbientLight(AmbientLightChunk* light);
    void FixLight(LightChunk* light);
    void FixTexture(TextureChunk* texture);
    void FixOccluder(OccluderChunk* occluder);
    void FixOccluderPart(OccluderChunk::Part* part);

    char* mBuffer;  // +0x00
};

// The first section of a loaded file; it follows the header of the file. The name is descriptive.
template <class T>
inline T* GetFirstChunk(char* buffer) {
    return (T*)((ChunkHeader*)buffer + 1);
}

} // namespace atn

#endif // ATN_CHUNKFILE_H
