// All shaders of the game. The names of the file and of its class are descriptive. It is not a part of Shader.cpp: both
// files have a constant 0.0f of their own.
#include "atn/ShaderManager.h"

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/LH_Model.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelChunk.h"
#include "atn/RenderConfig.h"

namespace atn {

// 0x80779368, name descriptive: files of the shaders
static const char* sShaderFiles[] = {
    "color.shader",
    "color_LS.shader",
    "default.shader",
    "default_Alpha.shader",
    "default_Alpha_LM.shader",
    "default_fadelm_LM.shader",
    "default_layer_MT.shader",
    "default_layer_MT_Alpha.shader",
    "default_layer_MT_Alpha_LM.shader",
    "default_LM.shader",
    "default_MT.shader",
    "default_MT_Alpha.shader",
    "default_MT_LM.shader",
    "default_MT_LM_RFX.shader",
    "emboss.shader",
    "emboss_Alpha.shader",
    "emboss_AMB_LS.shader",
    "emboss_LM.shader",
    "emboss_LS.shader",
    "emboss_MT.shader",
    "emboss_MT_LM.shader",
    "emboss_RF.shader",
    "emboss_Spec.shader",
    "emboss_Spec_Alpha.shader",
    "emboss_Spec_AMB_LS.shader",
    "emboss_Spec_FB.shader",
    "emboss_Spec_LM.shader",
    "emboss_Spec_LM_FB.shader",
    "emboss_Spec_LS.shader",
    "emboss_Spec_MT.shader",
    "emboss_Spec_RF.shader",
    "emboss_Spec_RFX.shader",
    "emboss_Spec_RF_LS.shader",
    "error_missing_material.shader",
    "error_missing_shader.shader",
    "error_missing_texture.shader",
    "error_unmatched_material.shader",
    "glass.shader",
    "glass_emboss.shader",
    "haze.shader",
    "lightshaft.shader",
    "moss.shader",
    "outline.shader",
    "outline_LS.shader",
    "reflect.shader",
    "reflect_RF.shader",
    "reflect_RFX.shader",
    "reflect_Spec.shader",
    "skin.shader",
    "skin_Spec.shader",
    "slime.shader",
    "slime_Spec_RF.shader",
    "smoke.shader",
    "soft_hair.shader",
    "soft_hair_Spec.shader",
    "specular.shader",
    "specular_Alpha.shader",
    "specular_Alpha_LM.shader",
    "specular_AMB.shader",
    "specular_AMB_LS.shader",
    "specular_AMB_RF.shader",
    "specular_LM_RF.shader",
    "specular_MT.shader",
    "specular_MT_LM.shader",
    "specular_RF.shader",
    "specular_Spec.shader",
    "specular_Spec_Alpha.shader",
    "specular_Spec_AMB_LS.shader",
    "specular_Spec_LM.shader",
    "specular_Spec_LS.shader",
    "specular_Spec_RF_LS.shader",
    "water.shader",
    "water_LM_RFX.shader",
    "water_RFX.shader",
    "water_uv.shader",
    "water_uv_RF.shader",
};

// Shaders for the negative material numbers, from -1 on.
// 0x80779498, name descriptive: shaders of GetSystemMaterial
static const char* sSystemShaderNames[] = {
    "error_missing_material",
    "error_missing_shader",
    "error_missing_texture",
    "error_unmatched_material",
};

static Material* sSystemMaterials[4];  // 0x807C75A0, name descriptive: materials of GetSystemMaterial

}  // namespace atn

atn::ShaderManager* atn::ShaderManager::instance_;

namespace atn {

void ShaderManager::CreateInstance() {
    instance_ = new (MEMORY_TAG_6, "", "", 0) ShaderManager;
}

ShaderManager::ShaderManager() {
    for (unsigned int i = 0; i < sizeof(sShaderFiles) / sizeof(sShaderFiles[0]); i++) {
        AddModel(sShaderFiles[i]);
    }
    CreateShaderLods();
}

void ShaderManager::AddModel(const char* name) {
    LH_Model* model = new (MEMORY_TAG_6, "", "", 0) LH_Model;
    model->LoadRequestWait(name);
    mModels.push_back(model);
    ModelChunk* chunk = model->GetChunk();
    if (chunk == 0) {
        return;  // the file is missing
    }
    for (int i = 0; i < chunk->mMaterialCount; i++) {
        const MaterialChunk* material = chunk->mMaterials[i];
        mShaders.push_back(new (MEMORY_TAG_6, "", "", 0) Shader(model, material));
    }
}

void ShaderManager::CreateShaderLods() {
    MindowsFolder* folder = RenderConfig::instance_->mFolder->AddFolder("ShaderLODs");
    for (std::vector<Shader*>::iterator it = mShaders.begin(); it != mShaders.end(); it++) {
        ShaderLod* shader = new (MEMORY_TAG_6, "", "", 0) ShaderLod;
        shader->AddShader(*it, 0.0f);
        mShaderLods.push_back(shader);
        shader->AddMindows(folder);
    }
}

ShaderLod* ShaderManager::FindShaderLod(const char* name) const {
    return FindShaderLod(crc32(name));
}

ShaderLod* ShaderManager::FindShaderLod(unsigned int crc) const {
    for (std::vector<ShaderLod*>::const_iterator it = mShaderLods.begin(); it != mShaderLods.end(); it++) {
        if (crc == crc32((*it)->mShaders[0].mShader->mChunk->mName)) {
            return *it;
        }
    }
    return 0;
}

inline Shader* ShaderManager::FindShader(const char* name) {
    unsigned int crc = crc32(name);
    for (std::vector<Shader*>::iterator it = mShaders.begin(); it != mShaders.end(); it++) {
        if (crc == crc32((*it)->mChunk->mName)) {
            return *it;
        }
    }
    return 0;
}

Material* ShaderManager::GetSystemMaterial(int materialNo) {
    int index = -1 - materialNo;
    if (sSystemMaterials[index] == 0) {
        sSystemMaterials[index] = FindShader(sSystemShaderNames[index])->CreateMaterial();
    }
    return sSystemMaterials[index];
}

}  // namespace atn
