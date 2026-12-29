#include "GameLoadBackground.h"

#include "MemoryTag.h"
#include "atn/NandManager.h"

#include <string.h>

GameLoadBackground* GameLoadBackground::SetTask(atn::Task* parent) {
    if (parent) {
        return new (MEMORY_TAG_1, "", "", 0) GameLoadBackground(parent);
    }
    return 0;
}

void GameLoadBackground::Execute() {
    int error;

    if (!mIsRunning) {
        return;
    }

    if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
        return;
    }

    EndTransfer();
}

void GameLoadBackground::Start(const char* name, signed char* buffer, unsigned int size, int offset) {
    int error;

    mBuffer = buffer;
    mSize = size;
    strcpy(mName, name);
    StartTransfer(0);
    atn::NandManager::instance_->LoadRequest(name, (char*)buffer, size, offset, error);
}

GameLoadBackground::~GameLoadBackground() {}
