#include "GameSaveBanner.h"

#include <revolution/NAND.h>
#include <string.h>
#include <wchar.h>

#include "GameSaveBackground.h"
#include "GameSaveLoadCommon.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/NandManager.h"
#include "tns/save_format.hpp"

// Values of the banner of the SDK, which its header does not have. The names are descriptive.
enum {
    BANNER_FLAG_NO_COPY = 1,
    BANNER_FLAG_BOUNCE = 0x10,  // the icon goes back and forth
    ICON_SPEED_END = 0,
    ICON_SPEED_FAST = 1,
    ICON_SPEED_NORMAL = 2,
    ICON_SPEED_SLOW = 3,
    ICON_SPEED_MASK = 3,
    ICON_SIZE = 0x1200
};

// Inferred, see MakeBanner. The name is descriptive.
enum { BANNER_NUM = 1 };

// Two bits for each icon. The name is descriptive.
#define SET_ICON_SPEED(banner, icon, speed) \
    ((banner)->iconSpeed = ((banner)->iconSpeed & ~(ICON_SPEED_MASK << ((icon) * 2))) | ((speed) << ((icon) * 2)))

GameSaveBanner* GameSaveBanner::instance_;

// The list of the pictures and texts of the banner. The name is descriptive.
static const char* const sBannerListName = "/savebanner/savebanner_xx.u16";

inline GameSaveBanner::GameSaveBanner(atn::Task* parent, GameSaveBackground* background)
    : atn::Task(parent), mBackground(background), mState(STATE_LIST_FILE), mIconNum(0) {
    mHasLastBanner = 0;
    mListFile.LoadRequest(sBannerListName);
}

GameSaveBanner* GameSaveBanner::SetTask(atn::Task* parent, GameSaveBackground* background) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) GameSaveBanner(parent, background);
    }
    return instance_;
}

GameSaveBanner::~GameSaveBanner() { instance_ = 0; }

bool GameSaveBanner::Query() {
    switch (mState) {
    case STATE_LIST_FILE: {
        if (mListFile.IsLoading()) {
            return false;
        }
        ReadBannerList();
        char name[0x100];
        int error;
        GameSaveLoadCommon::GetSaveBannerFilename(name);
        atn::NandManager::instance_->LoadRequest(name, (char*)&mLastBanner, GetSize(), 0, error);
        mState = STATE_LAST_BANNER;
    }
    case STATE_LAST_BANNER: {
        int error;
        if (!atn::NandManager::instance_->IsProcessing(error)) {
            if (error == 0) {
                mHasLastBanner = 1;
            }
            mState = STATE_BANNER_FILES;
        } else {
            return false;
        }
    }
    case STATE_BANNER_FILES:
        if (mBannerFile.IsLoading()) {
            return false;
        }
        for (int i = 0; i < mIconNum; i++) {
            if (mIconFiles[i].IsLoading()) {
                return false;
            }
        }
        mState = STATE_READY;
        break;
    }
    return true;
}

void GameSaveBanner::ReadBannerList() {
    atn::CsvTabU csv((const wchar_t*)mListFile.GetBuffer(), mListFile.GetSize() / sizeof(wchar_t));
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] == L';' || cell[0] == 0) {
            continue;
        }
        char name[0x100];
        if (wcscmp(cell, L"Title") == 0) {
            mTitle = csv.GetNextCell();
        } else if (wcscmp(cell, L"Comment") == 0) {
            mComment = csv.GetNextCell();
        } else if (wcscmp(cell, L"Banner") == 0) {
            atn::Font::Order()->ConvertSjis(name, csv.GetNextCell(), sizeof(name));
            mBannerFile.LoadRequest(name);
        } else if (wcscmp(cell, L"Icon") == 0) {
            atn::Font::Order()->ConvertSjis(name, csv.GetNextCell(), sizeof(name));
            mIconFiles[mIconNum].LoadRequest(name);
            cell = csv.GetNextCell();
            if (wcscmp(cell, L"FAST") == 0) {
                mIconSpeeds[mIconNum] = ICON_SPEED_FAST;
            } else if (wcscmp(cell, L"SLOW") == 0) {
                mIconSpeeds[mIconNum] = ICON_SPEED_SLOW;
            } else {
                mIconSpeeds[mIconNum] = ICON_SPEED_NORMAL;
            }
            mIconNum++;
        } else if (wcscmp(cell, L"Animation") == 0) {
            if (wcscmp(csv.GetNextCell(), L"BOUNCE") == 0) {
                mAnimeFlag = BANNER_FLAG_BOUNCE;
            } else {
                mAnimeFlag = 0;
            }
        }
    } while (csv.NextLine());
}

inline void GameSaveBanner::SetIcon(unsigned int index) {
    memcpy((u8*)mBanner.iconTexture + index * ICON_SIZE, mIconFiles[index].GetBuffer(), ICON_SIZE);
    SET_ICON_SPEED(&mBanner, index, mIconSpeeds[index]);
}

inline void GameSaveBanner::MakeBanner() {
    memset(&mBanner, 0, sizeof(mBanner));
    // Inferred: a loop of one turn. It leaves no instructions, but only with a loop between them and the call do the two texts
    // get the registers of 0x803B9670. What it counts is not proven; Inventory and db/ColliAttrTable have such loops too.
    const wchar_t* comment = mComment.c_str();
    const wchar_t* title = mTitle.c_str();
    for (int i = 0; i < BANNER_NUM; i++) {
        NANDInitBanner(&mBanner + i, 0, title, comment);
    }
    memcpy(mBanner.bannerTexture, mBannerFile.GetBuffer(), sizeof(mBanner.bannerTexture));
    for (int i = 0; i < mIconNum; i++) {
        SetIcon(i);
    }
    if (mIconNum < NAND_BANNER_ICON_MAX_FRAME) {
        SET_ICON_SPEED(&mBanner, mIconNum, ICON_SPEED_END);
    }
    mBanner.flags = mBanner.flags | mAnimeFlag | BANNER_FLAG_NO_COPY;
    // As in the file, also to compare it with mLastBanner
    tns::save::swapBanner(mBanner);
}

void GameSaveBanner::SaveBanner() {
    if (mState < STATE_READY) {
        return;
    }
    MakeBanner();

    bool isChanged = true;
    int size = GetSize();
    if (mHasLastBanner != 0 && memcmp(&mLastBanner, &mBanner, size) == 0) {
        isChanged = false;
    }
    if (isChanged) {
        char name[0x40];
        GameSaveLoadCommon::GetSaveBannerFilename(name);
        mBackground->Start(name, (const signed char*)&mBanner, size, 0, 1);
    }
}

// Removed by the linker. Reconstructed from the text "banner.bin" at 0x8075009D, which stands behind the "" of SetTask;
// NandManager puts the home directory in front of such a name. The name and body are not proven.
int GameSaveBanner::SaveRequest(int& error) {
    MakeBanner();
    return atn::NandManager::instance_->SaveRequest("banner.bin", (const char*)&mBanner, GetSize(), 0, error);
}

void GameSaveBanner::Execute() {}

int GameSaveBanner::GetSize() const { return mIconNum * ICON_SIZE + offsetof(NANDBanner, iconTexture); }
