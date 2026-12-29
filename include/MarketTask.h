#ifndef MARKETTASK_H
#define MARKETTASK_H

#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/static_vector.h"
#include "db/Item.h"

// One item of the market. The three flags are numbers of global flags.
struct MarketEntry {
    MarketEntry() : mItemId(0), mPriceFlag(0), mPaidFlag(0), mNumFlag(0) {}
    MarketEntry(int itemId, int priceFlag, int paidFlag, int numFlag)
        : mItemId(itemId), mPriceFlag(priceFlag), mPaidFlag(paidFlag), mNumFlag(numFlag) {}

    int mItemId;   // +0x00
    int mPriceFlag;  // +0x04, flag with the place in the price table (MarketTask::GetPrice)
    int mPaidFlag;  // +0x08, flag with the money that was paid (MarketTask::AddBoughtItem)
    int mNumFlag;  // +0x0C, flag with the number that was bought (MarketTask::AddBoughtItem)
};

class MarketTask : public atn::Task {
public:
    static MarketTask* SetTask(atn::Task* parent);  // 0x804A1DDC, name descriptive

    static MarketTask* instance_;  // 0x8087F578, name descriptive as in the sister classes

    explicit MarketTask(atn::Task* parent);  // 0x804A1E44
    virtual ~MarketTask();                   // 0x804A2078
    virtual bool Query();                    // 0x804A2128
    virtual void Execute();                  // 0x804A2294
    virtual void Draw();                     // 0x804A2338

    void UpdatePrices();                // 0x804A233C, name descriptive: moves the prices on
    int IsMarketItem(int id) const;     // 0x804A24C4, name descriptive
    int GetPrice(int id) const;         // 0x804A251C, name descriptive
    // 0x804A26DC: price flag of the first item (251) modulo 11. The only caller does not use it; meaning unknown
    int fn_804A26DC() const;
    int GetAveragePrice(int id) const;  // 0x804A2724, name descriptive: what the player has paid on average
    void AddBoughtItem(int id, int num);  // 0x804A2800, name descriptive: adds bought items to the flags
    void ClearBoughtItem(int id);       // 0x804A28F8, name descriptive: clears those flags

private:
    // Inlined in MarketTask::IsMarketItem and GetPrice; the name is descriptive.
    const MarketEntry* FindEntry(int id) const {
        if (id >= ITEM_PUMPKIN && id <= ITEM_PUMPKIN_OVERRIPE) {
            id = ITEM_PUMPKIN_SMALL;
        }
        const MarketEntry* entry = mEntries.begin();
        for (unsigned int i = 0; i < mEntries.size(); i++, entry++) {
            if (id == entry->mItemId) {
                return entry;
            }
        }
        return 0;
    }

    int mField48;                                  // +0x48, only set by the constructor
    int mInterval;                                 // +0x4C
    float mPower;                                  // +0x50
    int mMessageId;                                // +0x54
    atn::static_vector<MarketEntry, 30> mEntries;  // +0x58
    atn::SoundHandle mSound;                       // +0x23C
    int mSoundTimer;                               // +0x240, frames left before the sound is stopped
    atn::MindowsScopePtr mFolder;                  // +0x244
};

#endif  // MARKETTASK_H
