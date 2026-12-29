#include "GameSaveLoadBackgroundCommon.h"

#include "GameSaveLoadCommon.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/NandManager.h"

#include <string.h>

GameSaveLoadBackgroundCommon::GameSaveLoadBackgroundCommon(atn::Task* parent)
    : atn::Task(parent), mIsSave(false), mSize(0), mWriteBuffer(0), mIsRunning(false) {}

int GameSaveLoadBackgroundCommon::GetLastError() const {
    if (atn::NandManager::instance_ != 0) {
        return atn::NandManager::instance_->mLastError;
    }
    return 0;
}

void GameSaveLoadBackgroundCommon::ClearSlot(int slot) {
    char name[0x100];
    int offset;

    GameSaveLoadCommon::GetSaveFilename(name, offset, slot);
    if (atn::NandManager::instance_ != 0) {
        int error;
        StartTransfer(1);
        atn::NandManager::instance_->SaveRequest(name, mWriteBuffer, sizeof(GameSaveWriteBuffer), offset, error);
    }
}

void GameSaveLoadBackgroundCommon::StartTransfer(int allocate) {
    mIsRunning = true;

    if (allocate) {
        mWriteBuffer = new (MEMORY_TAG_1, "", "", 0) char[sizeof(GameSaveWriteBuffer)];
        memset(mWriteBuffer, 0, sizeof(GameSaveWriteBuffer));
    }
}

void GameSaveLoadBackgroundCommon::EndTransfer() {
    mIsRunning = false;

    if (mWriteBuffer) {
        delete[] mWriteBuffer;
        mWriteBuffer = 0;
    }
}
