#include "atn/Shader.h"

#include <stdio.h>

#include "MemoryTag.h"
#include "atn/StateConvert.h"
#include "atn/Crc.h"
#include "atn/ErrorMessage.h"
#include "atn/MindowsFolder.h"
#include "std/algorithm_more.h"

namespace atn {

Shader::Shader(LH_Model* model, const MaterialChunk* chunk) : mChunk(chunk) {
    mSlots.Create(mChunk->mTextureNameNum, MEMORY_TAG_6);
    mSlotNo.Create(mChunk->mTextureNameNum, MEMORY_TAG_6, "");
    for (unsigned int i = 0; i < mSlots.size(); i++) {
        const char* name = mChunk->mTextureNames[i];
        TextureType type = MaterialTexture::FindType(name);
        if (type == TEXTURE_TYPE_NONE) {
            char text[256];
            sprintf(text, "Shader '%s' has invalid texture '%s'\n", mChunk->mName.get(), name);
            text[255] = 0;
            ErrorMessage::instance_->AddError(text);
        }
        Slot slot;
        slot.mType = type;
        slot.mDefault = 0;
        slot.mMap = i;
        const char* file = Material::GetSystemTextureFile(type);
        if (file != 0) {
            MaterialTexture* texture = new (MEMORY_TAG_6, "", "", 0) MaterialTexture(-1);
            slot.mDefault = texture;
            texture->InitFromChunk(mChunk, i);
            texture->LoadTexture(file, 1);
            texture->UpdateTexObj();
        }
        mSlots[i] = slot;
    }
    std::sort(mSlots.GetData(), mSlots.GetData() + mSlots.size());
    for (unsigned int i = 0; i < mSlots.size(); i++) {
        mSlotNo[mSlots[i].mMap] = i;
    }
}

Shader::~Shader() {}

Material* Shader::CreateMaterial() {
    Material* material = new (MEMORY_TAG_6, "", "", 0) Material(this);
    material->mNameCrc = crc32(mChunk->mName);
    material->mShaderCrc = crc32(mChunk->mName);
    material->SetMatColor(mChunk->mMatColor);
    material->mSpecColor = mChunk->mSpecColor;
    material->mAmbColor = mChunk->mAmbColor;
    for (int i = 0; i < 3; i++) {
        material->mRegColor[i].r = mChunk->mRegColors[i][0];
        material->mRegColor[i].g = mChunk->mRegColors[i][1];
        material->mRegColor[i].b = mChunk->mRegColors[i][2];
        material->mRegColor[i].a = mChunk->mRegColors[i][3];
    }
    material->mState.mFog = mChunk->mFogNo != -1;
    material->mState.mCullBack = mChunk->mCullMode == 2;
    material->mLighting = -1;
    material->mTextureNum = mChunk->mTexMapNum;
    material->mTextures = new (MEMORY_TAG_6, "", "", 0) MaterialTexture[mChunk->mTexMapNum];
    for (int i = 0; i < material->GetNumTextures(); i++) {
        material->GetTexture(i)->InitFromChunk(mChunk, i);
    }
    material->mMatSrc = mChunk->mChannels[0].mMatSrc;
    material->mSpecSrc = mChunk->mChannels[1].mMatSrc;
    material->mAmbSrc = mChunk->mChannels[0].mAmbSrc;
    material->mSpecAmbSrc = mChunk->mChannels[1].mAmbSrc;
    material->mColorSwap.r = mChunk->mSwapTables[3][0];
    material->mColorSwap.g = mChunk->mSwapTables[3][1];
    material->mColorSwap.b = mChunk->mSwapTables[3][2];
    material->mColorSwap.a = mChunk->mSwapTables[3][3];
    material->mReflectivity = mChunk->mKonstColors[0].r / 255.0f;
    material->mState.mBlend = mChunk->mBlendMode == 1;
    material->mState.mAlphaTest = ToGXCompare(mChunk->mAlphaFunc) != GX_ALWAYS;
    material->mState.mAlphaRef = mChunk->mAlphaRef;
    material->mState.mAlphaFunc = ToGXCompare(mChunk->mAlphaFunc);
    material->mState.mDepthTest = mChunk->mDepthTest;
    material->mState.mDepthFunc = ToGXCompare(mChunk->mDepthFunc);
    material->mState.mDepthWrite = mChunk->mDepthWrite;
    material->UpdatePass();
    return material;
}

ShaderLod::ShaderLod() : mRefCount(0) {}

ShaderLod::~ShaderLod() {}

void ShaderLod::AddShader(Shader* shader, float distance) {
    std::vector<Entry>::iterator it = mShaders.begin();
    std::vector<Entry>::iterator end = mShaders.end();
    for (; it != end; ++it) {
        if (distance < it->mDistance) {
            break;
        }
    }
    Entry entry;
    entry.mShader = shader;
    entry.mDistance = distance;
    mShaders.insert(it, entry);
}

void ShaderLod::CreateMaterial(Material** material) const {
    *material = mShaders[0].mShader->CreateMaterial();
}

void ShaderLod::AddMindows(MindowsFolder* parent) {
    MindowsFolder* folder = parent->AddFolder(mShaders[0].mShader->mChunk->mName);
    folder->AddInt("RefCount", &mRefCount, 0, 10000000, 0, 0, 0);
    for (unsigned int i = 0; i < mShaders.size(); i++) {
        folder->AddFloat(mShaders[i].mShader->mChunk->mName, &mShaders[i].mDistance, 0.0f, 10000.0f, 1.0f, 0, 0);
    }
    // Not used, but the game creates and destroys a vector of structs here (0x800C5030).
    std::vector<Entry> shaders;
}

}  // namespace atn
