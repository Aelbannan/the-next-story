#include "ColliAttrManager.h"
#include "CharaTask.h"
#include "MemoryTag.h"
#include "atn/Color.h"
#include "atn/EffectManager.h"
#include "atn/IRender.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Scene.h"
#include "atn/SoundHandle.h"
#include "atn/SoundManager.h"
#include "db/ColliAttrTable.h"
#include "db/MapTable.h"

#include <stdio.h>
#include <string.h>

// Appended to the sound name, indexed by the side argument of PlaySe.
static const char* const sideNames[] = {"", "_L", "_R"};

ColliAttrManager* ColliAttrManager::instance_;

// Inferred: inlined in ColliAttrManager::PlayEff, whose stack places ask for a function. The name is descriptive.
static inline void PlayEffFile(const atn::Task* owner, const atn::EffFile& eff, const atn::Vector3& position,
                               const atn::Vector3& rotation, float scale, const atn::Color& color) {
    atn::eff::nbEffGroup(owner, 0);
    atn::EffectManager::instance_->PlayEx(&eff, -1, 0, 0, &position, &rotation, scale, &color, 0, -1, 1);
}

ColliAttrManager* ColliAttrManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) ColliAttrManager(parent);
    }
    return instance_;
}

ColliAttrManager::~ColliAttrManager() {
    instance_ = 0;
    DestroyAttrs();
    mEfp.Destroy();
}

bool ColliAttrManager::Query() {
    return IsChildTaskAllQueried();
}

void ColliAttrManager::Execute() {
    if (mLoading != 0) {
        int loading = 0;
        for (unsigned int i = 0; i < mAttrs.size(); i++) {
            for (int j = 0; j < EFF_NUM; j++) {
                if (mAttrs[i].mEffs[j].IsLoading()) {
                    loading = 1;
                }
            }
        }
        if (mEfp.IsLoading()) {
            loading = 1;
        }
        mLoading = loading;
    }
}

void ColliAttrManager::Draw() {}

void ColliAttrManager::CreateColliAttrListFromMapID(int mapType, int mapNo, int subNo) {
    if (mapType == -1) {
        DestroyAttrs();
        mAttrs.Create(33);
        LoadAllAttrs();
        mLoading = 1;
    } else {
        DestroyAttrs();
        mEfp.Destroy();
        mAttrs.Create(16);
        const db::MapIDTable* param = db::GetMapIdTableFromId(mapType, mapNo, subNo);
        if (param != 0) {
            for (unsigned int i = 0; i < mAttrs.size(); i++) {
                LoadAttr(i, param->mAttrIds[i]);
            }
            if (strcmp("", param->mEfpName) != 0) {
                mEfp.LoadRequest(param->mEfpName);
            }
        } else {
            LoadAttr(0, 18);
            for (unsigned int i = 1; i < 16; i++) {
                LoadAttr(i, 0);
            }
        }
        mLoading = 1;
    }
}

void ColliAttrManager::LoadAttr(unsigned int index, int attrId) {
    const ColliAttrTable* param = GetColliAttrTable(attrId);
    if (param != 0) {
        mAttrs[index].mId = attrId;
        for (int i = 0; i < EFF_NUM; i++) {
            char path[32];
            sprintf(path, "/effect/%s", param->mEffNames[i]);
            if (param->mEffNames[i][0] != 0) {
                mAttrs[index].mEffs[i].LoadRequest(path);
            }
        }
        for (int i = 0; i < SE_NUM; i++) {
            SetSeName(index, i, param->mSeNames[i]);
        }
    }
}

const atn::EffFile* ColliAttrManager::GetEff(int attrId, int effNo) {
    for (unsigned int i = 0; i < mAttrs.size(); i++) {
        if (attrId == mAttrs[i].mId) {
            return &mAttrs[i].mEffs[effNo];
        }
    }
    return 0;
}

void ColliAttrManager::PlayEffByName(const char* name, const CharaTask* chara, int useNode,
                                     unsigned int nodeCrc, const atn::Vector3& offset) {
    PlayEff(GetEffTypeIndex(name), chara, useNode, nodeCrc, offset);
}

void ColliAttrManager::PlayEff(int effNo, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                               const atn::Vector3& offset) {
    atn::Vector3 position;
    atn::Vector3 rotation = chara->GetRotation();
    atn::RenderManager* render = atn::RenderManager::instance_;
    const atn::Scene* scene = render->FindScene(chara->GetModel()->GetBoundSphere());
    unsigned int argb = scene->mEffectColor.ToArgb();

    atn::ColliResult result;
    int attrId = CheckAttr(&result, chara, useNode, nodeCrc);
    if (attrId < 0) {
        return;
    }
    if (attrId == COLLI_ATTR_WATER_KNEE || attrId == COLLI_ATTR_WATER_WAIST) {
        return;
    }
    position = result.mPosition + offset;
    if (attrId == COLLI_ATTR_WATER || attrId == COLLI_ATTR_MUDDY_WATER) {
        position.y = -chara->GetModel()->GetScene()->mReflectPlane.mDistance *
                         chara->GetModel()->GetScene()->mReflectPlane.mNormal.y +
                     0.01f;
    }
    if (attrId == COLLI_ATTR_HEALING_SPRING) {
        position.y += 1.0f;
    }
    if (mLoading == 0) {
        const atn::EffFile* eff = GetEff(attrId, effNo);
        if (eff != 0) {
            PlayEffFile(this, *eff, position, rotation, 1.0f, atn::Color(argb));
        }
    }
}

void ColliAttrManager::PlaySe(const char* name, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                              const atn::Vector3& offset, int side, float volume) {
    PlaySe(GetSeTypeIndex(name), chara, useNode, nodeCrc, offset, side, volume);
}

void ColliAttrManager::PlaySe(int seNo, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                              const atn::Vector3& offset, int side, float volume) {
    if (mEnableSe == 0) {
        return;
    }
    atn::ColliResult result;
    int attrId = CheckAttr(&result, chara, useNode, nodeCrc);
    if (attrId < 0) {
        return;
    }
    atn::Vector3 position;
    position = result.mPosition + offset;
    PlaySe(attrId, seNo, position, side, volume);
}

void ColliAttrManager::PlaySe(int attrId, int seNo, const atn::Vector3& position, int side, float volume) {
    if (mLoading == 0) {
        const char* seName = GetSeName(attrId, seNo);
        if (seName == 0) {
            seName = GetSeName(0, seNo);
        }
        if (seName != 0) {
            char sideName[32];
            if (side != 0) {
                sprintf(sideName, "%s%s", seName, sideNames[side]);
                seName = sideName;
            }
            atn::SoundHandle sound = atn::SE::Play(seName, position, volume, 0, -1);
            if (atn::SoundManager::instance_ != 0) {
                sound.SetPitch(atn::SoundManager::instance_->GetRandomPitch(), 0);
            }
        }
    }
}

void ColliAttrManager::PlayMapEfp(const CharaTask* chara) {
    if (mLoading == 0 && chara != 0 && mEfp.mCore != 0) {
        atn::Color color;
        atn::Vector3 rotation;
        atn::Vector3 position;
        rotation.Set(0.0f, 0.0f, 0.0f);
        position.Set(0.0f, 0.0f, 0.0f);
        color.r = 1.0f;
        color.g = 1.0f;
        color.b = 1.0f;
        color.a = 1.0f;
        atn::EffectManager::instance_->PlayEfp(mEfp, chara->GetModel(), 0, position, rotation, 1.0f, color, -1, -1, 1);
    }
}

int ColliAttrManager::CheckAttr(atn::ColliResult* result, const CharaTask* chara, int useNode,
                                unsigned int nodeCrc) {
    atn::Vector3 start;
    atn::Vector3 end;
    if (useNode != 0) {
        const atn::ModelBase& model = chara->mModel;
        start = model.GetNodeMatrixByCrc(nodeCrc)->GetTranslation() + atn::Vector3(0.0f, 5.0f, 0.0f);
    } else {
        start = chara->GetPosition() + atn::Vector3(0.0f, 5.0f, 0.0f);
    }
    end = start + atn::Vector3(0.0f, -15.0f, 0.0f);
    if (mForceAttrId >= 0) {
        result->mPosition = start;
        result->mPosition.y = 0.0f;
        return mForceAttrId;
    }
    atn::ColliList* colliList = atn::ColliList::instance_;
    if (colliList->FindSegmentHit(result, start, end, chara->GetColliMask(), &chara->mColliCapsule, 0)) {
        if (result->mAttribute != 0) {
            return result->mAttribute->mId;
        }
        return -1;
    }
    return -1;
}
