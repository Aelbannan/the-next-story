#include "GameSaveTask.h"

#include "GameSaveBackground.h"
#include "MemoryTag.h"
#include "atn/CalenderTime.h"
#include "atn/DrawHelper.h"
#include "atn/Loader.h"
#include "atn/Pad.h"

#include <string.h>

GameSaveTask* GameSaveTask::SetTask(atn::Task* parent, GameSaveBackground* background) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) GameSaveTask(parent, background);
    }
    return 0;
}

GameSaveTask::~GameSaveTask() {}

bool GameSaveTask::Query() {
    atn::Loader::sInstance->SetNowLoading(0);
    if (mBackground != 0 && mBackground->IsProcessing()) {
        return false;
    }
    if (UpdateReadHeaders() == 0) {
        return true;
    }
    return false;
}

void GameSaveTask::Execute() {
    if (mShowList == 0) {
        return;
    }

    switch (mState) {
        case STATE_INIT:
            mState = STATE_SELECT;
            break;

        case STATE_SELECT:
            if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) ||
                atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
                mCursor = mCursor == 0 ? 16 : mCursor - 1;
            } else if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
                       atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
                mCursor = (mCursor + 1) % 17;
            }

            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                if (!mHeaders[mCursor].IsEnable()) {
                    mBuffer.GetGameSaveData()->Save();
                    mHeaders[mCursor].Create(*mBuffer.GetGameSaveData(), atn::GetCalenderTime());
                    memcpy(mBuffer.GetGameSaveDataHeader(), &mHeaders[mCursor], sizeof(GameSaveDataHeader));
                    if (mBackground != 0) {
                        mBackground->Start(mBuffer, mCursor, 1);
                    }
                    mState = STATE_SAVING;
                } else {
                    mState = STATE_OVERWRITE;
                    mOverwrite = 0;
                }
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                mState = STATE_CLOSE;
            }
            break;

        case STATE_OVERWRITE:
            if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) ||
                atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
                mOverwrite = !mOverwrite;
            }

            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                mState = STATE_SELECT;
                if (mOverwrite != 0) {
                    mBuffer.GetGameSaveData()->Save();
                    mHeaders[mCursor].Create(*mBuffer.GetGameSaveData(), atn::GetCalenderTime());
                    memcpy(mBuffer.GetGameSaveDataHeader(), &mHeaders[mCursor], sizeof(GameSaveDataHeader));
                    if (mBackground != 0) {
                        mBackground->Start(mBuffer, mCursor, 1);
                    }
                    mState = STATE_SAVING;
                }
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                mState = STATE_SELECT;
            }
            break;

        case STATE_SAVING:
            if (mBackground != 0) {
                if (!mBackground->IsProcessing()) {
                    mState = STATE_SELECT;
                }
            } else {
                mState = STATE_SELECT;
            }
            break;

        case STATE_DELETING:
            if (mBackground != 0) {
                if (!mBackground->IsProcessing()) {
                    mState = STATE_SELECT;
                }
            } else {
                mState = STATE_SELECT;
            }
            break;
    }
}

void GameSaveTask::Draw() {
    if (mShowList == 0) {
        return;
    }

    DrawSlotList(mHeaders);

    switch (mState) {
        case STATE_OVERWRITE:
            atn::DrawHelper::instance_->DrawD2Rect(180.0f, 180.0f, 0.0f, 200.0f, 200.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFont(200.0f, 200.0f, 0.0f, 16.0f, 16.0f, "上書きしますか？",
                                                 0xFFFFFFFF, true, 1, 0.0f, false);
            atn::DrawHelper::instance_->DrawFont(250.0f, 240.0f, 0.0f, 16.0f, 16.0f, "はい",
                                                 mOverwrite != 0 ? 0xFFFFFF00 : 0xFFFFFFFF, true, 1, 0.0f, false);
            atn::DrawHelper::instance_->DrawFont(250.0f, 260.0f, 0.0f, 16.0f, 16.0f, "いいえ",
                                                 mOverwrite == 0 ? 0xFFFFFF00 : 0xFFFFFFFF, true, 1, 0.0f, false);
            break;

        case STATE_SAVING:
            atn::DrawHelper::instance_->DrawD2Rect(180.0f, 180.0f, 0.0f, 200.0f, 200.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFont(200.0f, 200.0f, 0.0f, 16.0f, 16.0f, "セーブ中です",
                                                 0xFFFFFFFF, true, 1, 0.0f, false);
            break;
    }
}

void GameSaveTask::StartSave(int slot) {
    if (mBackground == 0) {
        mState = STATE_SELECT;
        return;
    }

    mBuffer.GetGameSaveData()->Save();
    mHeaders[slot].Create(*mBuffer.GetGameSaveData(), atn::GetCalenderTime());
    memcpy(mBuffer.GetGameSaveDataHeader(), &mHeaders[slot], sizeof(GameSaveDataHeader));
    if (mBackground != 0) {
        mBackground->Start(mBuffer, slot, 1);
    }
    mState = STATE_SAVING;
}

void GameSaveTask::StartDelete(int slot) {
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
