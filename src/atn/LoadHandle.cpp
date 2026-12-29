#include "atn/LoadHandle.h"

#include "atn/LoadCore.h"
#include "atn/Loader.h"
#include "atn/WaitCallback.h"

#include <revolution/OS.h>

namespace atn {

LoadHandle::LoadHandle() : mCore(0) {}

LoadHandle::~LoadHandle() {
    if (mCore != 0) {
        mCore->Release();
    }
}

int LoadHandle::GetState() const {
    return mCore != 0 ? mCore->GetState() : 0;
}

const char* LoadHandle::GetName() const {
    return mCore != 0 ? mCore->mName : 0;
}

unsigned int LoadHandle::GetFileNameCrc() const {
    return mCore != 0 ? mCore->mNameCrc : 0;
}

int LoadHandle::IsLoading() const {
    if (mCore != 0) {
        return mCore->GetState() == STATE_LOADING || mCore->GetState() == STATE_READ;
    }
    return 0;
}

void LoadHandle::Release() {
    if (mCore != 0) {
        mCore->Release();
        mCore = 0;
    }
}

void LoadHandle::LoadRequestWait(const char* name) {
    LoadRequest(name);
    if (mCore != 0) {
        while (true) {
            Loader::sInstance->Execute();
            if (gWaitCallback != 0) {
                gWaitCallback->CallAll();
            }
            mCore->Setup();
            if (!IsLoading()) {
                break;
            }
            OSSleepTicks(OS_MSEC_TO_TICKS(1));
        }
    }
}

void LoadHandle::Copy(LoadHandle* other) {
    Release();
    mCore = other->mCore;
    if (mCore != 0) {
        mCore->AddRef();
    }
}

} // namespace atn
