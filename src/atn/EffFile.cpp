#include "atn/EffFile.h"

#include "atn/EffectManager.h"
#include "atn/LoadEffect.h"

namespace atn {

// 0x80237518
EffFile::EffFile() : mData(0) {}

// 0x802375C4
EffFile::~EffFile() {
    Destroy();
}

// 0x80237654
void EffFile::LoadRequest(const char* name) {
    Destroy();
    mHandle.LoadRequest(name);
}

// 0x802376D0
int EffFile::IsLoading() {
    if (mHandle.IsLoading()) {
        return 1;
    }
    if (mData == 0) {
        mData = mHandle.GetEffect();
    }
    return 0;
}

// 0x8023772C
void EffFile::Destroy() {
    if (mData != 0) {
        if (EffectManager::instance_ != 0) {
            EffectManager::instance_->StopFile(this);
        }
        mHandle.Release();
        mData = 0;
    }
}

// 0x80237784
int EffFile::GetEndFrame(int frame) const {
    return mData != 0 ? CalcEndFrame(mData, frame) : 0;
}

// 0x8023779C
int EffFile::GetEndFrame() const {
    return mData != 0 ? mData->mEndFrame : 0;
}

}  // namespace atn
