#include "atn/LoadCore.h"

#include <string.h>

#include "atn/Crc.h"
#include "atn/ErrorMessage.h"
#include "atn/Loader.h"


namespace atn {

LoadCore::LoadCore(const char* name) : mState(LoadHandle::STATE_LOADING), mReadSkipped(0) {
    if (name != mName) {
        unsigned int len = strlen(name);
        len++;
        memcpy(mName, name, len);
    }
    mRefCount = 1;
    mBufferSize = 0;
    mBuffer = 0;
    mPack = 0;
    mNameCrc = atn::crc32(mName);
}

LoadCore::~LoadCore() {
    Clear();
}

void LoadCore::AddRef() {
    mRefCount++;
}

void LoadCore::Release() {
    mRefCount--;
    if (mRefCount == 0) {
        atn::Loader::sInstance->mCoreReleased = 1;
    }
}

void LoadCore::SetState(int state) {
    mState = state;
    if (mState == LoadHandle::STATE_ERROR) {
        if (atn::ErrorMessage::instance_ != 0) {
            atn::ErrorMessage::instance_->AddLoadError(mName);
        }
    }
}

void LoadCore::Clear() {
    if (mBuffer != 0) {
        if (mPack == 0) {
            atn::Loader::sInstance->FreeFile(mBuffer);
        }
    }
    mBuffer = 0;
    mBufferSize = 0;
}

void LoadCore::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        SetState(LoadHandle::STATE_READY);
    }
}

} // namespace atn
