#include "GameSaveBackground.h"

#include "Config.h"
#include "GameSaveLoadCommon.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/Loader.h"
#include "atn/NandManager.h"
#include "tns/save_format.hpp"

#include <string.h>

GameSaveBackground* GameSaveBackground::SetTask(atn::Task* parent) {
    if (parent) {
        return new (MEMORY_TAG_1, "", "", 0) GameSaveBackground(parent);
    }
    return 0;
}

bool GameSaveBackground::Query() {
    return IsChildTaskAllQueried() != 0;
}

void GameSaveBackground::Execute() {
    int error;

    if (!mIsRunning) {
        return;
    }

    if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
        return;
    }

    EndTransfer();

    if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->mLastError != 0) {
        mSlot = -1;
        return;
    }

    if (mWriteInfo) {
        char name[0x100];
        int offset;

        mWriteInfo = false;
        GameSaveLoadCommon::GetSaveFilename(name, offset, -1);
        Start(name, (const signed char*)&mSystemSaveFile, sizeof(mSystemSaveFile), offset, 0);
    }

    if (mSlot >= 0) {
        if (mSlot == 0) {
            gHasCheckPoint = 1;
            gIsCheckPointBroken = 0;
        } else {
            gHasSaveData = 1;
        }
        mSlot = -1;
    }
}

void GameSaveBackground::Start(const GameSaveWriteBuffer& buffer, int slot, int hideLoading) {
    char name[0x100];
    int offset;

    if (Config::instance_->mNoSave != 0) {
        return;
    }

    GameSaveLoadCommon::GetSaveFilename(name, offset, slot);
    mWriteInfo = true;
    mSlot = slot;
    mSystemSaveData.Save();
    mSystemSaveFile = mSystemSaveData;
    mSystemSaveFile.Swap();
    // EndTransfer frees it.
    StartTransfer(1);
    tns::save::encodeSlot(buffer, mWriteBuffer);
    Start(name, (const signed char*)mWriteBuffer, tns::save::SLOT_SIZE, offset, hideLoading);
}

void GameSaveBackground::Start(const char* name, const signed char* buffer, unsigned int size, int offset,
                               int hideLoading) {
    int error;

    if (hideLoading != 0 && atn::Loader::sInstance->mLoadingScreenEnabled != 0) {
        if (atn::Loader::sInstance != 0) {
            atn::Loader::sInstance->HideLoading();
        }
    }

    mBuffer = buffer;
    mSize = size;
    strcpy(mName, name);
    StartTransfer(0);
    atn::NandManager::instance_->SaveRequest(name, (const char*)buffer, size, offset, error);
}

GameSaveBackground::~GameSaveBackground() {}
