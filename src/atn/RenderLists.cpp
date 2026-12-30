#include "atn/RenderLists.h"

#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"

#include <string.h>

namespace atn {

// The buffer has no memory before its first use.
static void SaveBuffer(tns::HostVector<char>& saved, const CommandBuffer& buffer) {
    if (buffer.GetUsed() != 0) {
        saved.assign(buffer.GetData(), buffer.GetData() + buffer.GetUsed());
    } else {
        saved.clear();
    }
}

void RenderLists::Save(const RenderManager* render) {
    SaveBuffer(mCommands, render->mCommands);
    SaveBuffer(mShapeCommands, DrawHelper::instance_->mCommands);
    memcpy(mLists, render->mLists, sizeof(mLists));
    memcpy(mListSizes, render->mListSizes, sizeof(mListSizes));
    mReflectionEnabled = render->mReflectionEnabled;
    mHelperLayer = DrawHelper::instance_->mLayer;
    mEffectDrawGroup = EffectManager::instance_ != 0 ? EffectManager::instance_->mDrawGroup : 0;
}

void RenderLists::Restore(RenderManager* render) {
    mLists[RenderManager::LAYER_COMPOSITE] = 0;
    mListSizes[RenderManager::LAYER_COMPOSITE] = 0;
    render->mCommands.Restore(mCommands.data(), static_cast<int>(mCommands.size()));
    DrawHelper::instance_->mCommands.Restore(mShapeCommands.data(), static_cast<int>(mShapeCommands.size()));
    memcpy(render->mLists, mLists, sizeof(mLists));
    memcpy(render->mListSizes, mListSizes, sizeof(mListSizes));
    render->mReflectionEnabled = mReflectionEnabled;
    DrawHelper::instance_->mLayer = mHelperLayer;
    if (EffectManager::instance_ != 0) {
        EffectManager::instance_->mDrawGroup = mEffectDrawGroup;
    }
}

}  // namespace atn
