#include "GameSaveLoadCommon.h"

#include "Config.h"
#include "GameTask.h"
#include "MapTask.h"
#include "atn/DrawHelper.h"
#include "atn/Loader.h"
#include "atn/NandManager.h"
#include "tns/save_format.hpp"

#include <revolution/NAND.h>
#include <stdio.h>
#include <string.h>

// The save file: 32 bytes, the slots, then the data of the system. The names are descriptive.
enum {
    SLOT_MAX = 17,
    SLOT_SIZE = tns::save::SLOT_SIZE,
    HEADER_SIZE = 0xC0,  // of a slot, as it is read
    SLOT_OFFSET = 0x20,
    SYSTEM_OFFSET = SLOT_OFFSET + SLOT_SIZE * SLOT_MAX,
    SYSTEM_SIZE = 0xA00,
    FILE_SIZE = SYSTEM_OFFSET + SYSTEM_SIZE
};

static const char* const sSaveFilename = "savedata.dat";
static const char* const sBannerFilename = "banner.bin";

GameSaveLoadCommon::GameSaveLoadCommon(atn::Task* parent)
    : atn::Task(parent), mCursor(0), mReadState(READ_NONE), mReadSlot(0), mLastSlot(0), mHasHeaders(0), mShowList(1) {}

GameSaveLoadCommon::~GameSaveLoadCommon() {}

void GameSaveLoadCommon::GetSaveFilename(char* name, int& offset, int slot) {
    if (Config::instance_->mNoSave != 0) {
        name[0] = 0;
        return;
    }

    char home[64];
    switch (NANDGetHomeDir(home)) {
    case NAND_RESULT_OK:
        break;
    default:
        return;
    }
    sprintf(name, "%s/%s\0", home, sSaveFilename);
    if (slot >= 0) {
        offset = SLOT_OFFSET + slot * SLOT_SIZE;
    } else {
        offset = 0;
    }
}

// Removed by the linker. Reconstructed from the texts 0x8074FFBF and 0x8074FFD0 and the name in LastWorld_tools.rso:
// each slot was once a file of its own. The body is not proven.
void GameSaveLoadCommon::GetSaveFilenameOld(char* name, int slot) {
    if (Config::instance_->mNoSave != 0) {
        name[0] = 0;
        return;
    }

    char home[64];
    switch (NANDGetHomeDir(home)) {
    case NAND_RESULT_OK:
        break;
    default:
        return;
    }
    if (slot >= 0) {
        sprintf(name, "%s/save%02d.dat\0", home, slot);
    } else {
        sprintf(name, "%s/save_sys.dat\0", home);
    }
}

void GameSaveLoadCommon::GetSystemFileName(char* name, int& offset) {
    if (Config::instance_->mNoSave != 0) {
        name[0] = 0;
        return;
    }

    char home[64];
    switch (NANDGetHomeDir(home)) {
    case NAND_RESULT_OK:
        break;
    default:
        return;
    }
    sprintf(name, "%s/%s\0", home, sSaveFilename);
    offset = SYSTEM_OFFSET;
}

void GameSaveLoadCommon::GetSaveBannerFilename(char* name) {
    if (Config::instance_->mNoSave != 0) {
        name[0] = 0;
        return;
    }

    char home[64];
    switch (NANDGetHomeDir(home)) {
    case NAND_RESULT_OK:
        break;
    default:
        return;
    }
    sprintf(name, "%s/%s\0", home, sBannerFilename);
}

void GameSaveLoadCommon::GetWholeSaveFilename(char* name, int& size) {
    if (Config::instance_->mNoSave != 0) {
        if (name != 0) {
            name[0] = 0;
        }
        size = 0;
        return;
    }

    if (name != 0) {
        char home[64];
        switch (NANDGetHomeDir(home)) {
        case NAND_RESULT_OK:
            break;
        default:
            return;
        }
        sprintf(name, "%s/%s\0", home, sSaveFilename);
    }
    size = FILE_SIZE;
}

void GameSaveLoadCommon::ReadSaveDataList() {
    if (Config::instance_->mNoSave != 0) {
        return;
    }

    // NAND reads to buffers that are aligned to 32 bytes. The alignment of header shows in the stack frame, that of
    // safeBuffer alone does not change the code.
    ALIGN(32) unsigned char header[HEADER_SIZE];
    ALIGN(32) unsigned char safeBuffer[0x8000];
    NANDFileInfo info;
    char name[0x100];
    char home[64];
    switch (NANDGetHomeDir(home)) {
    case NAND_RESULT_OK:
        break;
    default:
        return;
    }

    for (int i = 0; i < SLOT_MAX; i++) {
        int offset;
        GetSaveFilename(name, offset, i);
        s32 result = NANDSimpleSafeOpen(name, &info, NAND_ACCESS_READ, safeBuffer, sizeof(safeBuffer));
        if (result == NAND_RESULT_OK) {
            result = NANDSeek(&info, offset, NAND_SEEK_BEG);
            // BUG: the file stays open if the seek fails.
            if (result == offset) {
                result = NANDRead(&info, header, sizeof(header));
                if (result == (s32)sizeof(header)) {
                    tns::save::decodeHeader(mHeaders[i], header);
                }
                NANDSimpleSafeClose(&info);
            }
        }
    }
    mHasHeaders = 1;
}

void GameSaveLoadCommon::StartReadHeaders(int slot) {
    if (Config::instance_->mNoSave != 0) {
        return;
    }

    mReadState = READ_OPEN;
    if (slot >= 0) {
        mReadSlot = slot;
        mLastSlot = slot;
    } else {
        mLastSlot = SLOT_MAX - 1;
        mReadSlot = 0;
        gHasCheckPoint = 0;
        gHasSaveData = 0;
    }
    mHasHeaders = 0;
}

int GameSaveLoadCommon::UpdateReadHeaders() {
    switch (mReadState) {
    case READ_NONE:
        return 0;
    case READ_OPEN: {
        char name[0x100];
        int offset;
        int error;
        memset(mHeaderBuffer, 0, sizeof(mHeaderBuffer));
        GetSaveFilename(name, offset, -1);
        if (atn::NandManager::instance_ != 0) {
            atn::NandManager::instance_->OpenRequest(name, error);
        }
        mReadState = READ_OPENING;
        break;
    }
    case READ_OPENING: {
        int error = 0;
        if (atn::NandManager::instance_ == 0 || !atn::NandManager::instance_->IsProcessing(error)) {
            if (error == 0) {
                mReadState = READ_START;
            } else {
                mReadState = READ_ERROR;
            }
        }
        break;
    }
    case READ_START: {
        char name[0x100];
        int offset;
        int error;
        GetSaveFilename(name, offset, mReadSlot);
        if (atn::NandManager::instance_ != 0) {
            atn::NandManager::instance_->ReadRequest(mHeaderBuffer, sizeof(mHeaderBuffer), offset, error);
        }
        mReadState = READ_READING;
        break;
    }
    case READ_READING: {
        int error = 0;
        if (atn::NandManager::instance_ == 0 || !atn::NandManager::instance_->IsProcessing(error)) {
            if (error == 0) {
                tns::save::decodeHeader(mHeaders[mReadSlot], mHeaderBuffer);
                if (mHeaders[mReadSlot].IsEnable()) {
                    if (mReadSlot == 0) {
                        if (gIsCheckPointBroken == 0) {
                            gHasCheckPoint = 1;
                        }
                    } else {
                        gHasSaveData = 1;
                    }
                }
                mReadSlot++;
                if (mReadSlot <= mLastSlot) {
                    mReadState = READ_START;
                } else {
                    mReadState = READ_CLOSE;
                }
            } else {
                mReadState = READ_ERROR;
            }
        }
        break;
    }
    case READ_CLOSE: {
        int error;
        if (atn::NandManager::instance_ != 0) {
            atn::NandManager::instance_->CloseRequest(error);
        }
        mReadState = READ_CLOSING;
        break;
    }
    case READ_CLOSING: {
        int error = 0;
        if (atn::NandManager::instance_ == 0 || !atn::NandManager::instance_->IsProcessing(error)) {
            if (error == 0) {
                mReadState = READ_NONE;
                mHasHeaders = 1;
            } else {
                mReadState = READ_ERROR;
            }
        }
        break;
    }
    case READ_ERROR:
        return 0;
    }

    if (mReadSlot < mLastSlot) {
        atn::Loader::sInstance->SetNowLoading(0);
    }
    return 1;
}

int GameSaveLoadCommon::ExistsFile(const char* name) {
    if (Config::instance_->mNoSave != 0) {
        return 0;
    }

    NANDStatus status;
    return NANDGetStatus(name, &status) == NAND_RESULT_OK;
}

void GameSaveLoadCommon::DrawSlotList(const GameSaveDataHeader* headers) {
    for (int i = 0; i < SLOT_MAX; i++) {
        const GameSaveDataHeader& header = headers[i];
        char text[0x100];
        if (!header.IsEnable()) {
            sprintf(text, "%02d  セーブされていません", i);
        } else {
            char mapName[0x100];
            MapTask::GetMapNameFromId(mapName, header.mMapInfo.mType, header.mMapInfo.mId, header.mMapInfo.mSubId);
            sprintf(text, "%02d  %d/%d/%d %d:%d:%d  Map %s", i, header.mTime.year, header.mTime.mon + 1,
                    header.mTime.mday, header.mTime.hour, header.mTime.min, header.mTime.sec, mapName);
        }
        atn::DrawHelper::instance_->DrawFont(100.0f, 80.0f + 18.0f * i, 0.0f, 16.0f, 16.0f, text,
                                             i == mCursor ? 0xFFFFFF00 : 0xFFFFFFFF, true, 1, 0.0f, false);
    }
}
