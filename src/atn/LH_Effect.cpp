#include "atn/LH_Effect.h"

#include "atn/File.h"
#include "atn/LoadEffect.h"
#include "atn/Loader.h"
#include "atn/ModelBase.h"
#include "MemoryTag.h"

#include <string.h>

#include <std/basic_string.h>

namespace atn {

LoadEffect::~LoadEffect() {
    for (unsigned int i = 0; i < mSub.mEntryNum; i++) {
        EffectEntry* entry = &mSub.mEntries[i];
        if (mSub.mResources[i].mModel != 0) {
            if (entry->mKind == EffectEntry::KIND_MODEL) {
                delete mSub.mResources[i].mModel;
            } else if (entry->mKind == EffectEntry::KIND_TEXTURE_PAIR) {
                delete mSub.mResources[i].mTextures;
            } else {
                delete mSub.mResources[i].mTexture;
            }
            mSub.mResources[i].mModel = 0;
        }
    }
    FreeEffectFile(&mSub);
}

void LoadEffect::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        if (mResourcesRequested != 0) {
            if (mRefCount == 0) {
                SetState(LoadHandle::STATE_DELETED);
            } else {
                int isLoading = 0;
                for (unsigned int i = 0; i < mSub.mEntryNum; i++) {
                    EffectEntry* entry = &mSub.mEntries[i];
                    if (mSub.mResources[i].mModel != 0) {
                        if (entry->mKind == EffectEntry::KIND_MODEL) {
                            if (mSub.mResources[i].mModel->IsLoading() != 0) {
                                isLoading = 1;
                            }
                        } else if (entry->mKind == EffectEntry::KIND_TEXTURE_PAIR) {
                            if (mSub.mResources[i].mTextures->IsLoading() != 0) {
                                isLoading = 1;
                            }
                        } else {
                            if (mSub.mResources[i].mTexture->IsLoading() != 0) {
                                isLoading = 1;
                            }
                        }
                    }
                }
                if (isLoading == 0) {
                    SetState(LoadHandle::STATE_READY);
                }
            }
        } else {
            if (ReadEffectFile((EffectFile*)mBuffer, &mSub) == 0) {
                Clear();
                SetState(LoadHandle::STATE_ERROR);
            }
            // This also runs after an error; mSub is still empty then.
            mSub.mFileName = GetName();
            std::string directory = FileGetBranchPath(GetName());
            for (unsigned int i = 0; i < mSub.mEntryNum; i++) {
                EffectEntry* entry = &mSub.mEntries[i];
                eff::InitTextureAnimation(entry);
                std::string path = directory + "/" + entry->mName;
                if (entry->mKind == EffectEntry::KIND_MODEL) {
                    ModelBase* model =
                        new (MEMORY_TAG_7, "", "", 0) ModelBase(ModelBase::ATTRIBUTE_NO_OCCLUSION |
                                                                ModelBase::ATTRIBUTE_NO_MOTION);
                    if (strcmp(entry->mSubName, "") != 0) {
                        std::string materialPath = directory + "/" + entry->mSubName;
                        model->LoadRequest(path.c_str(), materialPath.c_str());
                    } else {
                        model->LoadRequest(path.c_str(), 0);
                    }
                    mSub.mResources[i].mModel = model;
                } else if (entry->mKind == EffectEntry::KIND_TEXTURE_PAIR) {
                    EffectTexturePair* textures = new (MEMORY_TAG_7, "", "", 0) EffectTexturePair;
                    if (strlen(entry->mName) != 0) {
                        textures->mTexture0.LoadRequest(path.c_str());
                    }
                    textures->mTexture0.SetWrap(1, 1);
                    path = directory + "/" + entry->mSubName;
                    textures->mTexture1.LoadRequest(path.c_str());
                    textures->mTexture1.SetWrap(1, 1);
                    mSub.mResources[i].mTextures = textures;
                } else if (strlen(entry->mName) != 0) {
                    FileChangeExtension(path, "texture");
                    Texture* texture = new (MEMORY_TAG_7, "", "", 0) Texture;
                    texture->LoadRequest(path.c_str());
                    texture->SetWrap(1, 1);
                    mSub.mResources[i].mTexture = texture;
                } else {
                    mSub.mResources[i].mTexture = 0;
                }
            }
            mResourcesRequested = 1;
        }
    }
}

eff::NB_EFF* LH_Effect::GetEffect() const {
    return mCore != 0 ? &((LoadEffect*)mCore)->mSub : 0;
}

void LH_Effect::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadEffect>(name, 1);
}

} // namespace atn
