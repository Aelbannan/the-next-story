#include "GameSystemSaveData.h"

#include "Config.h"
#include "GameTask.h"

#include <string.h>

GameSystemSaveData::GameSystemSaveData() : mChapterNo(0), mUnk04(0), mSaveSlot(0), mFlags(0) {
    memset(mUnk0C, 0, sizeof(mUnk0C));
}

void GameSystemSaveData::Save() {
    mChapterNo = GameTask::instance_->GetChapterNo();
    if (Config::instance_ != 0) {
        mSaveSlot = Config::instance_->mSaveSlot;
        if (Config::instance_->mSaveTutorialShown) {
            mFlags |= FLAG_TUTORIAL_SHOWN;
        }
    }
}

void GameSystemSaveData::Swap() {}

int GameSystemSaveData::IsBroken() {
    if (0 > mChapterNo || 999999 < mChapterNo) {
        return 1;
    }
    if (0 > mUnk04 || 999 < mUnk04) {
        return 1;
    }
    if (0 > mSaveSlot || 17 <= mSaveSlot) {
        return 1;
    }
    return 0;
}
