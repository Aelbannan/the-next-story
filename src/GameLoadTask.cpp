#include "GameLoadTask.h"

#include "GameLoadBackground.h"
#include "MP/ManagerMP.h"
#include "MemoryTag.h"
#include "Sequence.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Pad.h"
#include "std/ios_base/Init.h"
#include "tns/save_format.hpp"

#include <stdio.h>
#include <string.h>

GameSaveData* GameLoadTask::saveData_ = 0;
GameSaveDataHeader GameLoadTask::backupHeader_;
int GameLoadTask::saveDataIndex_ = -1;
int GameLoadTask::saveDataVersion_ = -1;

static const char* sNewText = "(New)";  // 0x8087DD68, name descriptive: text of an empty entry

GameLoadTask* GameLoadTask::SetTask(atn::Task* parent, const Option& option) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) GameLoadTask(parent, option);
    }
    return 0;
}

GameLoadTask::GameLoadTask(atn::Task* parent, const Option& option)
    : GameSaveLoadCommon(parent), mState(STATE_INIT), mOption(option), mUseTestHeaders(false), mUnkDB1(false) {
    mBackground = GameLoadBackground::SetTask(this);
    if (!mOption.mSequence.empty()) {
        ReadSaveDataList();
    } else if (mOption.mMode != 0) {
        StartReadHeaders(-1);
    }
}

GameLoadTask::~GameLoadTask() {}

bool GameLoadTask::Query() {
    return UpdateReadHeaders() == 0;
}

// Inlined in GameLoadTask::Execute, which does not need the size. Descriptive name.
static inline char* ReadFile(const char* name) {
    unsigned int size;
    char* buffer = atn::FileReadBuffer(name, size, false);
    return buffer;
}

void GameLoadTask::Execute() {
    if (mShowList == 0) {
        return;
    }

    switch (mState) {
        case STATE_INIT:
            mState = STATE_SELECT;
            break;

        case STATE_SELECT:
            if (mOption.mSequence == "Multiplayer") {
            }

            if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) ||
                atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
                if (mOption.mSequence == "Multiplayer") {
                    mCursor = mCursor < 0 ? 16 : mCursor - 1;
                } else {
                    mCursor = mCursor == 0 ? 16 : mCursor - 1;
                }
            } else if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
                       atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
                mCursor = (mCursor + 1) % 17;
            }

            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                if (mCursor < 0) {
                    mState = STATE_CLOSE;
                } else if (mUseTestHeaders) {
                    if (mTestHeaders[mCursor].IsEnable()) {
                        char filename[256];
                        sprintf(filename, "/test/savedata/savedata.dat");
                        if (saveData_ != 0) {
                            delete saveData_;
                            saveData_ = 0;
                        }
                        saveData_ = new (MEMORY_TAG_1, "", "", 0) GameSaveData();

                        int offset;
                        char* buffer = ReadFile(filename);
                        GetSaveFilename(filename, offset, mCursor);
                        tns::save::decodeData(*saveData_, buffer + offset + tns::save::HEADER_SIZE,
                                              mTestHeaders[mCursor].mVersion);
                        atn::FileFreeBuffer(buffer, false);
                        saveData_->Swap();
                        mState = STATE_CLOSE;
                    }
                } else if (mHeaders[mCursor].IsEnable()) {
                    StartLoad(mCursor);
                }
            }

            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                Sequence::instance_->SetNextSequence("Title");
                DeleteTask();
            }
            break;

        case STATE_LOADING:
            if (!mBackground->IsProcessing()) {
                mState = STATE_CLOSE;
            }
            break;

        case STATE_CLOSE:
            if (!mUseTestHeaders && mCursor >= 0) {
                if (saveData_ != 0) {
                    delete saveData_;
                    saveData_ = 0;
                }

                saveData_ = new (MEMORY_TAG_1, "", "", 0) GameSaveData();
                saveDataIndex_ = mCursor;
                saveDataVersion_ = mHeaders[mCursor].mVersion;
                if (saveDataVersion_ < 4) {
                    tns::save::decodeData(*saveData_, &mBuffer[0x38], saveDataVersion_);
                } else {
                    tns::save::decodeData(*saveData_, &mBuffer[tns::save::HEADER_SIZE], saveDataVersion_);
                }
                saveData_->Swap();
            }
            Sequence::instance_->SetNextSequence(mOption.mSequence.c_str());
            DeleteTask();
            break;
    }
}

void GameLoadTask::MakeSaveData(int slot) {
    if (slot < 0) {
        return;
    }

    if (saveData_ != 0) {
        delete saveData_;
        saveData_ = 0;
    }

    saveData_ = new (MEMORY_TAG_1, "", "", 0) GameSaveData();
    saveDataIndex_ = slot;
    saveDataVersion_ = mHeaders[slot].mVersion;
    if (saveDataVersion_ < 4) {
        tns::save::decodeData(*saveData_, &mBuffer[0x38], saveDataVersion_);
    } else {
        tns::save::decodeData(*saveData_, &mBuffer[tns::save::HEADER_SIZE], saveDataVersion_);
    }
    saveData_->Swap();
}

void GameLoadTask::Draw() {
    if (mShowList == 0) {
        return;
    }

    if (mUseTestHeaders) {
        DrawSlotList(mTestHeaders);
    } else {
        DrawSlotList(mHeaders);
    }

    if (mOption.mSequence == "Multiplayer") {
        const char* text;
        if (gLanPlayerNum == 0) {
            text = sNewText;
        } else {
            static char sLanMatchText[64];  // 0x807C85C0, name descriptive: text with the number of players
            sprintf(sLanMatchText, "(New) *** Enable LAN MATCH players:%d ***", gLanPlayerNum);
            text = sLanMatchText;
        }
        atn::DrawHelper::instance_->DrawFont(100.0f, 62.0f, 0.0f, 16.0f, 16.0f, text,
                                             mCursor == -1 ? 0xFFFFFF00 : 0xFFFFFFFF, true, 1, 0.0f, false);
    }

    if (mUseTestHeaders) {
        atn::DrawHelper::instance_->DrawFont(60.0f, 40.0f, 0.0f, 16.0f, 16.0f, "Debug Data",
                                             0xFF00FFFF, true, 1, 0.0f, false);
    }
}

void GameLoadTask::StartLoad(int slot) {
    char filename[256];
    int offset;

    GetSaveFilename(filename, offset, slot);
    memset(mBuffer, 0, sizeof(mBuffer));
    mBackground->Start(filename, mBuffer, sizeof(mBuffer), offset);
    memcpy(&backupHeader_, &mHeaders[slot], sizeof(GameSaveDataHeader));
    mState = STATE_LOADING;
}

void GameLoadTask::DeleteSlot(int slot) {
    if (mBackground == 0) {
        mState = STATE_SELECT;
        return;
    }

    if (mBackground != 0) {
        mBackground->ClearSlot(slot);
        memset(&mHeaders[slot], 0, sizeof(GameSaveDataHeader));
    }
    mState = STATE_DELETING;
}
