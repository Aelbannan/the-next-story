// The name of the file is descriptive.
#include "atn/MotionSetRefHolder.h"

#include "atn/ErrorMessage.h"
#include "atn/Loader.h"
#include "atn/PackFile.h"

#include <stdio.h>

namespace atn {

void MotionSetRefHolder::Load(const char* name, int inPlace, int temporary, int wait) {
    Release();
    mPtr = Loader::sInstance->FindPreloadPack(name);
    if (mPtr == 0 && temporary != 0) {
        char headerName[0x100];
        sprintf(headerName, "%sh", name);
        mPtr = Loader::sInstance->LoadPreloadPack(name, headerName, wait);
    }
    if (mPtr != 0) {
        mPtr->Load();
        mPtr->mUseInPlace = inPlace;
        mPtr->mAutoDelete = temporary;
    } else {
        ErrorMessage::instance_->AddLoadError(name);
    }
}

void MotionSetRefHolder::Load(const char* name, int inPlace, int temporary) {
    Release();
    mPtr = Loader::sInstance->FindPreloadPack(name);
    if (mPtr == 0 && temporary != 0) {
        char headerName[0x100];
        sprintf(headerName, "%sh", name);
        mPtr = Loader::sInstance->LoadPreloadPack(name, headerName, 1);
    }
    if (mPtr != 0) {
        mPtr->LoadWait();
        mPtr->mUseInPlace = inPlace;
        mPtr->mAutoDelete = temporary;
    } else {
        ErrorMessage::instance_->AddLoadError(name);
    }
}

void MotionSetRefHolder::Release() {
    if (mPtr != 0) {
        mPtr->mRefCount--;
    }
    mPtr = 0;
}

int MotionSetRefHolder::IsLoading() {
    return mPtr != 0 ? mPtr->IsLoading() : 0;
}

}  // namespace atn
