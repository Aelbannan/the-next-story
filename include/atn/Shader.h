#pragma once
#ifndef ATN_SHADER_H
#define ATN_SHADER_H

#include "atn/Material.h"
#include "atn/SimpleArray.h"
#include "std/vector.h"

namespace atn {

class LH_Model;
class MindowsFolder;

// sizeof 0x14 (allocated in ModelBase::CreateMaterials). The name is in LastWorld_tools.rso.
class Shader {
public:
    Shader(LH_Model* model, const MaterialChunk* chunk);  // 0x800C41D0
    ~Shader();                                            // 0x800C49F0

    Material* CreateMaterial();  // 0x800C4A90, name descriptive: creates a material with the settings of the chunk

    // Texture that the shader reads, sizeof 0xC. The names are descriptive.
    struct Slot {
        Slot() : mType(TEXTURE_TYPE_NONE), mMap(-1), mDefault(0) {}  // 0x800C442C

        // For the sort in the constructor.
        bool operator<(const Slot& other) const {
            bool result = mType < other.mType;
            return result;
        }

        TextureType GetType() const { return mType; }
        int GetMap() const { return mMap; }

        TextureType mType;            // +0x00: MaterialTexture::mType of the texture
        int mMap;                     // +0x04: number of the texture in the chunk
        MaterialTexture* mDefault;    // +0x08: used if the material has none
    };

    // Inlined in atn::LoadTextureMatrices, where only the registers show them; the names are descriptive.
    const MaterialChunk* GetChunk() const { return mChunk; }
    int GetSlotNo(int texture) const { return mSlotNo[texture]; }

    SimpleArray<Slot> mSlots;     // +0x00: sorted by type (std::sort)
    SimpleArray<int> mSlotNo;     // +0x08: slot of each texture of the chunk
    const MaterialChunk* mChunk;  // +0x10
};

// Shaders for the levels of detail, sizeof 0x10 (allocated in ModelBase::CreateMaterials). The name
// is in LastWorld_tools.rso.
class ShaderLod {
public:
    struct Entry {
        // The vector copies the entries member by member, not with memmove (0x800C507C).
        Entry& operator=(const Entry& other) {
            mShader = other.mShader;
            mDistance = other.mDistance;
            return *this;
        }

        Shader* mShader;  // +0x00
        float mDistance;  // +0x04
    };

    ShaderLod();   // 0x800C4E38
    ~ShaderLod();  // 0x800C4E50

    void AddShader(Shader* shader, float distance);    // 0x800C4ECC, name descriptive: adds one
    void CreateMaterial(Material** material) const;    // 0x800C4F38, name descriptive: creates a material for it
    void AddMindows(MindowsFolder* parent);            // 0x800C4F70, name descriptive: adds the debug menu

    int mRefCount;                // +0x00
    std::vector<Entry> mShaders;  // +0x04
};

}  // namespace atn

#endif  // ATN_SHADER_H
