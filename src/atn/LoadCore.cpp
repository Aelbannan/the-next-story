#include "atn/LoadCore.h"

#include <string.h>

#include "atn/Crc.h"
#include "atn/ErrorMessage.h"
#include "atn/Loader.h"
#include "atn/MemoryManager.h"
#include "MemoryTag.h"

#include <macros.h>
#include <tns/endian.hpp>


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

// The text files are big-endian UTF-16 with a byte order mark, and the game reads them as arrays of wchar_t.
void LoadCore::ConvertText() {
    const char* extension = strrchr(mName, '.');
    if (extension == 0 || strcmp(extension, ".u16") != 0 || mBuffer == 0 || mBufferSize < sizeof(u16)) {
        return;
    }
    // Without the mark the text of an archive that is used in place was converted before.
    if (tns::be_load<u16>(mBuffer) != 0xFEFF) {
        return;
    }
    unsigned int length = mBufferSize / sizeof(u16);
    if constexpr (sizeof(wchar_t) == sizeof(u16)) {
        tns::be_swap_in_place<u16>(mBuffer, length);
    } else {
        unsigned int size = length * sizeof(wchar_t);
        wchar_t* text = (wchar_t*)MemoryManager::Instance()->AllocFromMem2(ROUND_UP(size + sizeof(wchar_t), 32), 0x20,
                                                                          MEMORY_TAG_2, "", "", 0, 0);
        for (unsigned int i = 0; i < length; i++) {
            text[i] = tns::be_load<u16>(mBuffer + i * sizeof(u16));
        }
        text[length] = L'\0';
        Clear();
        mPack = 0;
        mBuffer = (char*)text;
        mBufferSize = size;
    }
}

void LoadCore::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        ConvertText();
        SetState(LoadHandle::STATE_READY);
    }
}

} // namespace atn
