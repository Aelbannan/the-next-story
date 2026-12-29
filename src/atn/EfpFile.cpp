#include "atn/EfpFile.h"

#include "atn/EffectManager.h"
#include "atn/LoadEfp.h"
#include "std/ios_base/Init.h"

namespace atn {

// 0x802377B8
EfpFile::EfpFile() : mCore(0) {}

// 0x8023780C
void EfpFile::LoadRequest(const char* name) {
    mHandle.LoadRequest(name);
}

// 0x8023781C
void EfpFile::Destroy() {
    if (mCore != 0) {
        if (EffectManager::instance_ != 0) {
            EffectManager::instance_->StopFile(this);
        }
        mHandle.Release();
        mCore = 0;
    }
}

// 0x80237874
int EfpFile::IsLoading() {
    if (!mHandle.IsLoading()) {
        mCore = mHandle.GetData();
        return 0;
    }
    return 1;
}

// 0x802378C4
int EfpFile::GetEndFrame() const {
    return mCore != 0 ? mCore->mLength : 0;
}

}  // namespace atn
