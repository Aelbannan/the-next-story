#include "atn/EffectManager.h"

#include <string.h>

#include "std/map.h"
#include "std/ostream.h"

#include "MemoryTag.h"
#include "atn/EffDraw.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LoadEfp.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelBase.h"
#include "atn/ModelInstance.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

namespace atn {

EffectManager* EffectManager::instance_;

// 0x80239794
void EffectManager::CreateDrawLists(int stripNum, int modelNum, int screenNum, int vertexNum) {
    eff::CreateDrawLists(stripNum, modelNum, screenNum, vertexNum);
}

EffectManager* EffectManager::SetTask(Task* parent, int emitterNum, int particleNum, int lightNum, int efpInfoNum) {
    if (instance_ == 0 && parent != 0) {
        instance_ = new (MEMORY_TAG_7, "", "", 0) EffectManager(parent, emitterNum, particleNum, lightNum, efpInfoNum);
    }
    return instance_;
}

EffectManager::EffectManager(Task* parent, int emitterNum, int particleNum, int lightNum, int efpInfoNum)
    : Task(parent), mCallback(0), mDisableCallback(0), mLastInfoNo(1), mStopInfoUpdate(0), mInfoFlags(0), mInGame(0), mDrawGroup(0) {
    mDirector.Create(emitterNum, particleNum, lightNum);
    mEfpInfoMax = efpInfoNum;
    mEfpInfos.reserve(efpInfoNum, MEMORY_TAG_7, "EfpInfoList");
}

EffectManager::~EffectManager() {
    mDirector.Destroy();
    instance_ = 0;
}

void EffectManager::Execute() {
    UpdateEfpInfo(0, 0, -1);
    UpdateEff();
}

void EffectManager::UpdateEff() { eff::UpdateEffects(&mDirector, 1.0f); }

void EffectManager::RemoveEndedAndCount() {
    if (mDirector.mBusy == 0) {
        mDirector.mBusy = 1;
        eff::RemoveEndedAndCount(&mDirector);
        mDirector.mBusy = 0;
    }
}

void EffectManager::Draw() {
    eff::RemoveEndedAndCount(&mDirector);
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_EFFECT, 0.0f);
    if ((mDirector.mUsedLayers & eff::NB_EFF_DIRECTOR::USED_LAYER_3D_OBJECT) ==
        eff::NB_EFF_DIRECTOR::USED_LAYER_3D_OBJECT) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_OBJECT, 0.0f);
    }
    if ((mDirector.mUsedLayers & eff::NB_EFF_DIRECTOR::USED_LAYER_REFLECT) ==
        eff::NB_EFF_DIRECTOR::USED_LAYER_REFLECT) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_REFLECT, -10000000.0f);
    }
}

void EffectManager::Render(RenderManager* renderManager) {
    eff::DrawEffects(&mDirector, mDrawGroup);
    mDrawGroup = 0;
}

int EffectManager::GroupCheck(const void* key, int group) {
    for (EfpInfo* info = mEfpInfos.begin(); info != mEfpInfos.end(); ++info) {
        if (info->mKey == key && (info->mGroup == group || group == eff::GROUP_ANY)) {
            return 1;
        }
    }
    return mDirector.GroupCheck(key, group);
}

void EffectManager::GroupClear(const void* key, int group, unsigned int stop) {
    int isFound = 0;
    for (EfpInfo* info = mEfpInfos.begin(); info != mEfpInfos.end();) {
        if (info->mKey == key && (info->mGroup == group || group == eff::GROUP_ANY)) {
            if (stop == 0) {
                info = mEfpInfos.erase(info);
            } else {
                info->mFrame = -1;
                ++info;
            }
            isFound = 1;
        } else {
            ++info;
        }
    }
    if (mDirector.mUsedEmitters != 0) {
        int num = mDirector.GroupClear(key, group, stop);
        isFound = isFound != 0 || num > 0;
    }
    if (mCallback != 0 && mDisableCallback == 0 && isFound != 0) {
        EffectManagerCallback::Param param;
        param.mType = EffectManagerCallback::Param::TYPE_STOP;
        param.mEff = 0;
        param.mKey = key;
        param.mGroup = group;
        param.mInfoFlags = 0;
        param.mStop = stop;
        param.mInfoId = 0;
        param.mNumber = 0;
        param.mKind = mDirector.mKind;
        mCallback->OnEffect(param);
    }
}

void EffectManager::GroupSetFlag(const void* key, int group, unsigned int flag) {
    for (unsigned int i = 0; i < mEfpInfos.size(); i++) {
        EfpInfo& info = mEfpInfos[i];
        if (info.mKey == key && (info.mGroup == group || group == eff::GROUP_ANY)) {
            info.mFlags |= flag;
        }
    }
    if (mDirector.mUsedEmitters != 0) {
        mDirector.GroupSetFlag(key, group, flag);
    }
}

void EffectManager::GroupClrFlag(const void* key, int group, unsigned int flag) {
    for (unsigned int i = 0; i < mEfpInfos.size(); i++) {
        EfpInfo& info = mEfpInfos[i];
        if (info.mKey == key && (info.mGroup == group || group == eff::GROUP_ANY)) {
            info.mFlags &= ~flag;
        }
    }
    if (mDirector.mUsedEmitters != 0) {
        mDirector.GroupClrFlag(key, group, flag);
    }
}

void EffectManager::GroupSkip(const void* key, int group, int count) {
    for (int i = 0; i < count; i++) {
        UpdateEfpInfo(key, group, -1);
    }
    if (mDirector.mUsedEmitters != 0) {
        mDirector.SkipGroup(key, group, count);
    }
}

void EffectManager::GroupSetColor(const void* key, int group, const Color* color) {
    for (unsigned int i = 0; i < mEfpInfos.size(); i++) {
        EfpInfo& info = mEfpInfos[i];
        if (info.mKey == key && (info.mGroup == group || group == eff::GROUP_ANY)) {
            info.mColor.r = color->r;
            info.mColor.g = color->g;
            info.mColor.b = color->b;
            info.mColor.a = color->a;
        }
    }
    mDirector.GroupSetColor(key, group, *color);
}

void EffectManager::GroupSetSpeed(const void* key, int group, const Vector3* speed) {
    for (unsigned int i = 0; i < mEfpInfos.size(); i++) {
        EfpInfo& info = mEfpInfos[i];
        if (info.mKey == key && (info.mGroup == group || group == eff::GROUP_ANY)) {
            info.mSpeed = *speed;
        }
    }
    mDirector.GroupSetSpeed(key, group, *speed);
}

void EffectManager::GroupSetStepScale(const void* key, int group, float scale) {
    for (unsigned int i = 0; i < mEfpInfos.size(); i++) {
        EfpInfo& info = mEfpInfos[i];
        if (info.mKey == key && (info.mGroup == group || group == eff::GROUP_ANY)) {
            info.mStep = scale;
        }
    }
    mDirector.GroupSetStepScale(key, group, scale);
}

void EffectManager::StopFile(const EffFile* eff) {
    mDirector.StopFile(eff);
    if (mCallback != 0 && mDisableCallback == 0) {
        EffectManagerCallback::Param param;
        param.mType = EffectManagerCallback::Param::TYPE_STOP;
        param.mEff = eff;
        param.mKey = 0;
        param.mGroup = 0;
        param.mInfoFlags = 0;
        param.mStop = 0;
        param.mInfoId = 0;
        param.mNumber = 0;
        param.mKind = mDirector.mKind;
        mCallback->OnEffect(param);
    }
}

inline void EffectManager::StopById(unsigned int id, int stop) {
    mDirector.StopById(id, stop);
    if (mCallback != 0 && mDisableCallback == 0) {
        EffectManagerCallback::Param param;
        param.mType = EffectManagerCallback::Param::TYPE_STOP;
        param.mEff = 0;
        param.mKey = 0;
        param.mGroup = 0;
        param.mInfoFlags = 0;
        param.mStop = stop;
        param.mInfoId = id;
        param.mNumber = 0;
        param.mKind = mDirector.mKind;
        mCallback->OnEffect(param);
    }
}

inline void EffectManager::StopByNumber(unsigned int number, int stop) {
    mDirector.StopByNumber(number, stop);
    if (mCallback != 0 && mDisableCallback == 0) {
        EffectManagerCallback::Param param;
        param.mType = EffectManagerCallback::Param::TYPE_STOP;
        param.mEff = 0;
        param.mKey = 0;
        param.mGroup = 0;
        param.mInfoFlags = 0;
        param.mStop = stop;
        param.mInfoId = 0;
        param.mNumber = number;
        param.mKind = mDirector.mKind;
        mCallback->OnEffect(param);
    }
}

void EffectManager::StopFile(const EfpFile* efp) {
    for (EfpInfo* info = mEfpInfos.begin(); info != mEfpInfos.end();) {
        if (info->mFile == efp) {
            const EfpCore* data = efp->mCore;
            for (unsigned int i = 0; i < data->mEntries.size(); i++) {
                if (info->mIndex >= 0 && info->mIndex != i) {
                    continue;
                }
                if (data->mEntries[i].mEnabled != 0) {
                    unsigned int id = info->mId + i;
                    StopById(id, 0);
                }
            }
            info = mEfpInfos.erase(info);
        } else {
            ++info;
        }
    }
}

void EffectManager::StopAll(int clearEfp) {
    if (clearEfp != 0) {
        mEfpInfos.clear();
    }
    mDirector.KillAll();
}

void EffectManager::KillKind(int kind) { mDirector.KillKind(kind); }

void EffectManager::StepKind(int kind) {
    UpdateEfpInfo(0, 0, kind);
    mDirector.StepKind(kind);
}

void EffectManager::DrawGroup(int drawGroup) {
    mDrawGroup = drawGroup;
    Draw();
}

void EffectManager::CreateTrails(unsigned int trailNum) { mDirector.CreateTrails(trailNum); }

unsigned int EffectManager::PlayEx(const EffFile* eff, int index, int type, const void* source, const Vector3* position,
                                   const Vector3* rotation, float scale, const Color* color, unsigned int locatorFlags,
                                   unsigned int life, int unused) {
    if (eff->mData == 0) {
        return 0;
    }
    eff::SetFile(eff);
    const eff::NB_EFF* sub = eff->mData;
    unsigned int number =
        mDirector.Play(sub, index, type, source, position, rotation, scale, color, locatorFlags, life);
    if (mInGame != 0) {
        unsigned int flags = 0;
        if (strstr(eff->mHandle.GetName(), "ef_mr") != 0) {
            flags |= eff::NB_EMIT::FLAG_REFLECT | eff::NB_EMIT::FLAG_REFLECT_ONLY;
        }
        if (flags != 0) {
            mDirector.SetFlagsByNumber(number, flags);
        }
    }
    if (mCallback != 0 && mDisableCallback == 0) {
        EffectManagerCallback::Param param;
        param.mType = EffectManagerCallback::Param::TYPE_PLAY;
        param.mEff = eff;
        param.mKey = eff::GetKey();
        param.mGroup = eff::GetGroup();
        param.mInfoFlags = mInfoFlags;
        param.mInfoId = eff::GetEffectId();
        param.mNumber = number;
        param.mIndex = index;
        param.mSourceType = type;
        param.mSource = source;
        param.mPosition = position != 0 ? *position : Vector3(0.0f, 0.0f, 0.0f);
        param.mRotation = rotation != 0 ? *rotation : Vector3(0.0f, 0.0f, 0.0f);
        param.mScale = scale;
        param.mColor = color != 0 ? *color : Color(1.0f, 1.0f, 1.0f, 1.0f);
        param.mLocatorFlags = locatorFlags;
        param.mLife = life;
        param.mKind = mDirector.mKind;
        mCallback->OnEffect(param);
    }
    return number;
}

int EffectManager::PlayEfp(const EfpFile& efp, const ModelBase* model, const ModelInstance* instance,
                           const Vector3& position, const Vector3& rotation, float scale, const Color& color, int index,
                           int effIndex, int unused) {
    if (efp.mCore == 0) {
        return 0;
    }
    if (mEfpInfos.size() >= mEfpInfoMax) {
        return 0;
    }
    mLastInfoNo++;
    if (mLastInfoNo >= 0x10000) {
        mLastInfoNo = 1;
    }
    EfpInfo info;
    info.mFile = &efp;
    info.mKey = eff::GetKey();
    info.mGroup = eff::GetGroup();
    info.mFlags = mInfoFlags;
    if (mDirector.mFadeNear != 0) {
        info.mFlags |= eff::NB_EMIT::FLAG_FADE_NEAR;
    }
    if (mDirector.mFadeFar != 0) {
        info.mFlags |= eff::NB_EMIT::FLAG_FADE_FAR;
    }
    if (instance != 0) {
        info.mInstance = instance;
        info.mFlags |= FLAG_INSTANCE;
    } else {
        info.mModel = model;
    }
    info.mFrame = 0;
    info.mPosition = position;
    info.mRotation = rotation;
    info.mScale = scale;
    info.mSpeed.Set(0.0f, 0.0f, 0.0f);
    info.mId = mLastInfoNo << 16;
    info.mIndex = index;
    info.mEffIndex = effIndex;
    info.mKind = mDirector.mKind;
    info.mDrawGroup = mDirector.mDrawGroup;
    info.mColor = color;
    info.mStep = 1.0f;
    info.mTime = 0.0f;
    mEfpInfos.push_back(info);
    return mLastInfoNo;
}

void EffectManager::UpdateEfpInfo(const void* key, int group, int kind) {
    if (mStopInfoUpdate != 0) {
        return;
    }
    for (EfpInfo* info = mEfpInfos.begin(); info != mEfpInfos.end();) {
        if ((info->mFlags & FLAG_STOPPED) == FLAG_STOPPED) {
            ++info;
            continue;
        }
        if (info->mFrame < 0) {
            if (mDirector.HasEffect(info->mId) == 0) {
                info = mEfpInfos.erase(info);
            } else {
                ++info;
            }
            continue;
        }
        if (key != 0 && !(info->mKey == key && (info->mGroup == group || group == eff::GROUP_ANY))) {
            ++info;
            continue;
        }
        if (kind >= 0 && info->mKind != kind) {
            ++info;
            continue;
        }
        info->mTime += info->mStep * RenderConfig::instance_->GetFrameStep();
        while (info->mTime >= 1.0f) {
            const EfpCore* data = info->mFile->GetCore();
            for (unsigned int i = 0; i < data->mEntries.size(); i++) {
                if (info->mIndex >= 0 && info->mIndex != i) {
                    continue;
                }
                const EfpCore::Entry& entry = data->mEntries[i];
                if (entry.mEnabled == 0) {
                    continue;
                }
                unsigned int id = info->mId + i;
                if (entry.mStart == info->mFrame) {
                    unsigned int type = entry.mType;
                    const void* source = info->mModel;
                    if (source != 0) {
                        if ((info->mFlags & FLAG_INSTANCE) == FLAG_INSTANCE) {
                            if (type == eff::Locator::TYPE_MODEL) {
                                source = &info->mInstance->mMtx;
                                type = eff::Locator::TYPE_MATRIX;
                            } else if (type == eff::Locator::TYPE_KEEP) {
                                int nodeNo = info->mInstance->mEntry->mModel.GetNodeNoByCrc(entry.mNodeId, 0);
                                if (nodeNo >= 0 && info->mInstance->mNodeMtx != 0) {
                                    source = &info->mInstance->mNodeMtx[nodeNo];
                                    type = eff::Locator::TYPE_MATRIX;
                                } else {
                                    type = eff::Locator::TYPE_NONE;
                                }
                            }
                        } else if (type == eff::Locator::TYPE_KEEP) {
                            const Matrix3x4* matrix = info->mModel->GetNodeMatrixByCrc(entry.mNodeId);
                            if (matrix != 0) {
                                source = matrix;
                                type = eff::Locator::TYPE_MATRIX;
                            } else {
                                type = eff::Locator::TYPE_NONE;
                            }
                        }
                    } else if (type != eff::Locator::TYPE_NONE && type != eff::Locator::TYPE_CAMERA) {
                        type = eff::Locator::TYPE_NONE;
                    }
                    Vector3 position = entry.mPosition;
                    Vector3 rotation = entry.mRotation;
                    float scale = entry.mScale;
                    Color color = entry.mColor * info->mColor;
                    position.Transform(EulerMatrix(info->mRotation));
                    position *= info->mScale;
                    position += info->mPosition;
                    rotation += info->mRotation;
                    scale *= info->mScale;
                    mDirector.mKind = info->mKind;
                    mDirector.mDrawGroup = info->mDrawGroup;
                    eff::nbEffGroup(info->mKey, info->mGroup);
                    eff::SetEffectId(id);
                    PlayEx(&entry.mFile, info->mEffIndex, type, source, &position, &rotation, scale, &color, entry.mLocatorFlags,
                           entry.mLife, 1);
                    mDirector.SetSpeedById(id, info->mSpeed);
                    mDirector.SetFlagsById(id, info->mFlags);
                    eff::nbEffGroup(0, 0);
                    eff::SetEffectId(0);
                    mDirector.mDrawGroup = 0;
                    mDirector.mKind = eff::NB_EMIT::KIND_NONE;
                } else if (entry.mEnd != 0 && entry.mEnd == info->mFrame) {
                    StopById(id, 1);
                }
            }
            info->mFrame++;
            info->mTime -= 1.0f;
        }
        const EfpCore* data = info->mFile->GetCore();
        if (info->mFrame >= data->mLastFrame && data->mLastFrame != 0 &&
            mDirector.HasEffect(info->mId) == 0) {
            info = mEfpInfos.remove(info);
        } else {
            ++info;
        }
    }
}

void EffectManager::SetEffectId(unsigned int id) { eff::SetEffectId(id); }

unsigned int EffectManager::PlayParam(const EffectManagerCallback::Param& param) {
    unsigned int number = 0;
    switch (param.mType) {
    case EffectManagerCallback::Param::TYPE_PLAY:
        eff::nbEffGroup(param.mKey, param.mGroup);
        eff::SetEffectId(param.mInfoId);
        number = PlayEx(param.mEff, param.mIndex, param.mSourceType, param.mSource, &param.mPosition, &param.mRotation,
                        param.mScale, &param.mColor, param.mLocatorFlags, param.mLife, 1);
        GroupSetFlag(param.mKey, param.mGroup, param.mInfoFlags);
        break;
    case EffectManagerCallback::Param::TYPE_STOP:
        if (param.mEff != 0) {
            StopFile(param.mEff);
        } else if (param.mInfoId != 0) {
            StopById(param.mInfoId, param.mStop);
        } else if (param.mNumber != 0) {
            StopByNumber(param.mNumber, param.mStop);
        } else {
            GroupClear(param.mKey, param.mGroup, param.mStop);
        }
        break;
    }
    return number;
}

// Removed by the linker. Reconstructed from the texts "filename,emit,ptcl,model,trace,vertex," at 0x8074309F, "," at
// 0x807430C6 and "tree::insert length error" at 0x807430C8, which stand behind the text of PlayEx, and from
// basic_ostream::operator<<(int) at 0x8023BA10 with the functions it needs, which only this file writes out. The numbers
// are counted like the ones of the director in 0x8022C3F0; the name and body are not proven.
void EffectManager::WriteEffCounts(std::basic_ostream<char, std::char_traits<char> >& stream) const {
    std::map<const EffFile*, EffCount> counts;
    for (const eff::NB_EMIT* emitter = mDirector.GetFirstEmitter(); emitter != 0;
         emitter = static_cast<const eff::NB_EMIT*>(emitter->mNext)) {
        EffCount& count = counts[emitter->mFile];
        const EffectParam* param = emitter->mParam;
        count.mEmitterNum++;
        for (const eff::NB_PTCL* particle = static_cast<const eff::NB_PTCL*>(emitter->mParticles); particle != 0;
             particle = static_cast<const eff::NB_PTCL*>(particle->mNext)) {
            count.mParticleNum++;
            if ((param->mFlags & EffectParam::FLAG_TRAIL) != 0) {
                int division = param->mSize.z > 1.0f ? (int)param->mSize.z : 1;
                count.mTrailNum++;
                count.mVertexNum += division * particle->mTrail.mCount * 2;
            } else if (emitter->mSub->mEntries[param->mEntry].mKind == EffectEntry::KIND_MODEL) {
                count.mModelNum++;
            } else {
                count.mVertexNum += 4;
            }
        }
    }

    stream << "filename,emit,ptcl,model,trace,vertex," << '\n';
    for (std::map<const EffFile*, EffCount>::const_iterator it = counts.begin(); it != counts.end(); ++it) {
        const EffCount& count = it->second;
        stream << it->first->mHandle.GetName() << "," << count.mEmitterNum << "," << count.mParticleNum << ","
               << count.mModelNum << "," << count.mTrailNum << "," << count.mVertexNum << "," << '\n';
    }
}

}  // namespace atn
