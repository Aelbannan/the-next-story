#pragma once
#ifndef ATN_SHADERMANAGER_H
#define ATN_SHADERMANAGER_H

#include "atn/Shader.h"
#include "std/vector.h"

namespace atn {

// All loaded shaders, sizeof 0x24. The name is descriptive.
class ShaderManager {
public:
    static ShaderManager* instance_;  // 0x8087EFE0, name descriptive as in the sister classes

    ShaderManager();            // inlined in ShaderManager::CreateInstance
    static void CreateInstance();  // 0x800C5644, name descriptive: creates atn::ShaderManager::instance_

    ShaderLod* FindShaderLod(const char* name) const;  // 0x800C5F5C, name descriptive
    ShaderLod* FindShaderLod(unsigned int crc) const;  // 0x800C5FF0, name descriptive
    // 0x800C607C, name descriptive: material that replaces a missing one, for a negative material number.
    Material* GetSystemMaterial(int materialNo);

private:
    // Inlined in the constructor, the names are descriptive.
    void AddModel(const char* name);
    void CreateShaderLods();
    Shader* FindShader(const char* name);  // inlined in ShaderManager::GetSystemMaterial, the name is descriptive

    std::vector<Shader*> mShaders;        // +0x00
    std::vector<LH_Model*> mModels;       // +0x0C: files of the shaders
    std::vector<ShaderLod*> mShaderLods;  // +0x18
};

}  // namespace atn

#endif  // ATN_SHADERMANAGER_H
