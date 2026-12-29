#include "MP/SaveLoad.h"

#include <string.h>

#include "GameLoadBackground.h"
#include "GameLoadTask.h"
#include "GameSaveBackground.h"
#include "GameSaveLoadCommon.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/CalenderTime.h"
#include "atn/Loader.h"
#include "atn/net/Manager.h"
#include "tns/save_format.hpp"

namespace MP {

SaveLoad* SaveLoad::SetTask(atn::Task* parent) {
    return new (MEMORY_TAG_1, "", "", 0) SaveLoad(parent);
}

SaveLoad::SaveLoad(atn::Task* parent)
    : atn::Task(parent), mSaveData(0), mSlot(-1), mVersion(-1), mLoad(0), mSave(0), mState(STATE_IDLE), mLastError(0) {
    mWriteBuffer.reset(new (MEMORY_TAG_1, "", "", 0) GameSaveWriteBuffer);
    mLoad = GameLoadBackground::SetTask(this);
    mSave = GameSaveBackground::SetTask(this);
}

SaveLoad::~SaveLoad() {
    if (mSaveData != 0) {
        delete mSaveData;
        mSaveData = 0;
        mSlot = -1;
    }
}

void SaveLoad::Execute() {
    switch (mState) {
    case STATE_IDLE:
        if (!mRequests.empty()) {
            Request& request = mRequests.front();
            if (request.mType == REQUEST_LOAD) {
                char name[0x100];
                int offset;
                GameSaveLoadCommon::GetSystemFileName(name, offset);
                mTransferBuffer.reset(new (MEMORY_TAG_1, "", "", 0) signed char[(request.mSize + 31) & ~31]);
                mLoad->Start(name, mTransferBuffer.get(), (request.mSize + 31) & ~31, offset);
                mState = STATE_LOAD;
            } else if (request.mType == REQUEST_SAVE) {
                char name[0x100];
                int offset;
                GameSaveLoadCommon::GetSystemFileName(name, offset);
                mTransferBuffer.reset(new (MEMORY_TAG_1, "", "", 0) signed char[(request.mSize + 31) & ~31]);
                // The only data that goes this way. The size of the request is that in the file.
                tns::save::encodeUserData(*(const atn::net::UserData*)request.mBuffer, mTransferBuffer.get());
                mSave->Start(name, mTransferBuffer.get(), request.mSize, offset, 1);
                mState = STATE_SAVE;
            } else if (request.mType == REQUEST_SAVE_SLOT) {
                mSave->Start(*(GameSaveWriteBuffer*)request.mBuffer, request.mSize, 1);
                mSave->SetWriteInfo(false);
                mState = STATE_SAVE;
            }
        }
        break;
    case STATE_LOAD:
        if (!mLoad->IsProcessing()) {
            if (mLoad->GetLastError() == 0) {
                Request& request = mRequests.front();
                tns::save::decodeUserData(*(atn::net::UserData*)request.mBuffer, mTransferBuffer.get());
                mState = STATE_IDLE;
            } else {
                mLastError = mLoad->GetLastError();
                mState = STATE_ERROR;
            }
            mRequests.pop_front();
        }
        atn::Loader::Order()->SetNowLoading(0);
        break;
    case STATE_SAVE:
        if (!mSave->IsProcessing()) {
            if (mSave->GetLastError() == 0) {
                mState = STATE_IDLE;
            } else {
                // BUG: the error is that of mSave.
                mLastError = mLoad->GetLastError();
                mState = STATE_ERROR;
            }
            mRequests.pop_front();
        }
        break;
    case STATE_ERROR:
        mState = STATE_IDLE;
        break;
    }
}

void SaveLoad::TakeSaveData() {
    mSaveData = GameLoadTask::GetSaveData();
    mSlot = GameLoadTask::GetSaveDataIndex();
    mVersion = GameLoadTask::GetSaveDataVersion();
    GameLoadTask::saveData_ = 0;
}

void SaveLoad::WriteSaveData() {
    if (mSaveData == 0 || mWriteBuffer.get() == 0 || mSlot < 0) {
        return;
    }
    mSaveData->SetCrc(mVersion);
    memcpy(mWriteBuffer->mData, mSaveData, sizeof(GameSaveData));
    mWriteBuffer->GetGameSaveDataHeader()->Create(*mWriteBuffer->GetGameSaveData(), atn::GetCalenderTime());
    mWriteBuffer->GetGameSaveDataHeader()->SetMembers(GameLoadTask::GetBackupHeader());
    mWriteBuffer->GetGameSaveDataHeader()->SetVersion(mVersion);
    mWriteBuffer->GetGameSaveDataHeader()->SetCrc();
    mRequests.push_back(Request(REQUEST_SAVE_SLOT, mWriteBuffer.get(), mSlot));
}

int SaveLoad::IsProcessing() const {
    if (mState == STATE_IDLE && mRequests.empty()) {
        return 0;
    }
    return 1;
}

int SaveLoad::AddRequest(RequestType type, void* buffer, int size) {
    mRequests.push_back(Request(type, buffer, size));
    return 1;
}

}  // namespace MP
