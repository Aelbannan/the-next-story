#include "MarketTask.h"

#include <stdlib.h>

#include "Config.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "TownTask.h"
#include "atn/SE.h"
#include "db/Item.h"
#include "db/MarketPrice.h"

MarketTask* MarketTask::instance_;

MarketTask* MarketTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) MarketTask(parent);
    }
    return instance_;
}

MarketTask::MarketTask(atn::Task* parent)
    : atn::Task(parent),
      mField48(0),
      mInterval(5400),
      mPower(1.0f),
      mMessageId(17001),
      mSoundTimer(0) {
    int priceFlag = GLOBAL_FLAG_MARKET_PRICE;
    int paidFlag = GLOBAL_FLAG_MARKET_PAID;
    int numFlag = GLOBAL_FLAG_MARKET_NUM;
    for (int i = 0; i < db::GetItemNum(); i++) {
        if (mEntries.full()) {
            break;
        }
        const db::Item* item = db::GetItemByIndex(i);
        if (item->mMenuCategory == db::Item::CATEGORY_TRADE && item->mPrice > 0) {
            mEntries.push_back(MarketEntry(item->mId, priceFlag, paidFlag, numFlag));
            priceFlag++;
            paidFlag++;
            numFlag++;
        }
    }
}

MarketTask::~MarketTask() {
    instance_ = 0;
    mSound.Stop(0, 0);
}

bool MarketTask::Query() {
    if (GameTask::instance_ != 0) {
        MarketEntry* entry = mEntries.begin();
        for (unsigned int i = 0; i < mEntries.size(); entry++, i++) {
            int count = GetMarketItemNum();
            int priceIndex = rand() % count * 58 + rand() % 58;
            GameTask::instance_->SetGlobalFlag(entry->mPriceFlag, priceIndex, 1);
        }
    }

    atn::MindowsFolder* folder = mFolder.CreateFolder("Market");
    folder->AddInt("Interval", &mInterval, 1, 999999, 1, 0, 0);
    folder->AddFloat("Power", &mPower, 0.0f, 10.0f, 0.1f, 0, 0);
    folder->AddInt("MessageId", &mMessageId, 0, 999999, 1, 0, 0);
    return true;
}

void MarketTask::Execute() {
    if (mSoundTimer > 0) {
        mSoundTimer--;
    }
    if (mSoundTimer <= 0 && mSound.GetCore() != 0) {
        mSound.Stop(90, 0);
    }
    if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_MARKET_STOPPED) != 1) {
        if (GameTask::instance_->mPlayTime != 0) {
            if (GameTask::instance_->mPlayTime % mInterval == 0) {
                UpdatePrices();
            }
        }
    }
}

void MarketTask::Draw() {
}

void MarketTask::UpdatePrices() {
    if (GameTask::instance_ != 0) {
        MarketEntry* entry = mEntries.begin();
        for (unsigned int i = 0; i < mEntries.size(); entry++, i++) {
            int priceIndex = GameTask::instance_->GetGlobalFlag(entry->mPriceFlag) + 1;
            if (priceIndex % 58 == 0) {
                int count = GetMarketItemNum();
                priceIndex = (rand() % count) * 58;
            }
            GameTask::instance_->SetGlobalFlag(entry->mPriceFlag, priceIndex, 0);
        }
    }

    GameTask* game = GameTask::instance_;
    if (game != 0 && game->IsQueriedTask()) {
        if (game->GetCurrentScene() == 0 || !game->GetCurrentScene()->IsQueriedTask()) {
            return;
        }
        if (game->GetState() != GameTask::STATE_PLAY || Config::instance_->GetKeyInput().IsPadDisable()) {
            return;
        }
        if (TownTask::instance_ != 0) {
            mSound.Stop(15, 0);
            mSound = atn::SE::Play("SE_VRTWN_017", 1.0f, 0, -1);
            mSound.FadeIn(60);
            mSoundTimer = 240;
        }
    }
}

int MarketTask::IsMarketItem(int id) const {
    if (FindEntry(id) != 0) {
        return 1;
    }
    return 0;
}

int MarketTask::GetPrice(int id) const {
    const db::Item* item = id > 0 ? db::GetItem(id) : 0;
    if (item != 0 && GameTask::instance_ != 0) {
        const MarketEntry* entry = FindEntry(id);
        if (entry != 0) {
            int priceIndex = GameTask::instance_->GetGlobalFlag(entry->mPriceFlag);
            float rate = GetMarketRate(priceIndex / 58, priceIndex % 58);
            if (rate > 100.0f) {
                rate = (rate - 100.0f) * mPower + 100.0f;
            }
            int chapterNo = GameTask::instance_->GetChapterNo();
            if (300000 <= chapterNo && chapterNo < 400000) {
                rate *= 3.0f;
            } else if (400000 <= chapterNo) {
                rate *= 4.0f;
            }

            int price = (int)(item->mPrice * rate / 100.0f);
            return (price / 10) * 10;
        }
        return item->mPrice;
    }
    return 0;
}

int MarketTask::fn_804A26DC() const { return GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_MARKET_PRICE) % 11; }

int MarketTask::GetAveragePrice(int id) const {
    const db::Item* item = id > 0 ? db::GetItem(id) : 0;
    if (item != 0 && GameTask::instance_ != 0) {
        const MarketEntry* entry = FindEntry(id);
        if (entry != 0) {
            int paid = GameTask::instance_->GetGlobalFlag(entry->mPaidFlag);
            int num = GameTask::instance_->GetGlobalFlag(entry->mNumFlag);
            if (num <= 0) {
                return 0;
            }
            return paid / num;
        }
    }
    return 0;
}

void MarketTask::AddBoughtItem(int id, int num) {
    const db::Item* item = id > 0 ? db::GetItem(id) : 0;
    if (item != 0 && GameTask::instance_ != 0) {
        const MarketEntry* entry = FindEntry(id);
        if (entry != 0) {
            int paid = GameTask::instance_->GetGlobalFlag(entry->mPaidFlag);
            int price = GetPrice(id);
            paid += price * num;
            GameTask::instance_->SetGlobalFlag(entry->mPaidFlag, paid, 0);
            int count = GameTask::instance_->GetGlobalFlag(entry->mNumFlag);
            count += num;
            GameTask::instance_->SetGlobalFlag(entry->mNumFlag, count, 0);
        }
    }
}

void MarketTask::ClearBoughtItem(int id) {
    const db::Item* item = id > 0 ? db::GetItem(id) : 0;
    if (item != 0 && GameTask::instance_ != 0) {
        const MarketEntry* entry = FindEntry(id);
        if (entry != 0) {
            GameTask::instance_->SetGlobalFlag(entry->mPaidFlag, 0, 0);
            GameTask::instance_->SetGlobalFlag(entry->mNumFlag, 0, 0);
        }
    }
}
