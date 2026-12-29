#ifndef GMK_ITEMSLOTTEXTCACHE_H
#define GMK_ITEMSLOTTEXTCACHE_H

#include "GameCamera.h"
#include "GameTask.h"
#include "Inventory.h"
#include "MapTask.h"
#include "atn/Task.h"
#include "db/TreasureBoxParam.h"
#include "gmk/DropItem.h"

namespace gmk {

class ItemSlotTextCache;
// Keeps the lists of items that a slot can show, sizeof 0xD8E8 (allocation in ItemSlot::Create). The names of the
// methods and members are descriptive. The type information (0x8078F368) says that the base class is not public.
class ItemSlotTextCache : private atn::Task {
public:
    static ItemSlotTextCache* instance_;  // 0x8087F4FC, name descriptive as in the sister classes

    // One list, sizeof 0x120C.
    struct Entry {
        Entry() { Clear(); }

        void Clear() {
            mTableId = 0;
            mKind = 0;
            mList.clear();
        }

        int mTableId;                    // +0x00, treasure table
        int mKind;                       // +0x04, DropItem::GetEffectNo of the item in the slot, -1 without one
        Inventory::CandidateList mList;  // +0x08
    };

    enum { ENTRY_MAX = 12 };

    explicit ItemSlotTextCache(atn::Task* parent)
        : atn::Task(parent), mNext(0), mMapType(-1), mMapId(0), mMapSubId(0) {}
    virtual ~ItemSlotTextCache() {
        instance_ = 0;
    }

    // Inlined in ItemSlot::Create.
    static void SetTask(atn::Task* parent) {
        if (instance_ == 0) {
            instance_ = new (MEMORY_TAG_1, "", "", 0) ItemSlotTextCache(parent);
        }
    }

    // Copies the list of a treasure table, only the items of the kind of itemId if that is not 0. Inlined in
    // ItemSlot::HasSeveralItems and 0x804515A8.
    void GetList(Inventory::CandidateList& list, int tableId, int itemId, int fromTreasureBox) {
        CheckMap();
        int index = -1;
        int kind = itemId > 0 ? DropItem::GetEffectNo(itemId) : -1;
        for (int i = 0; i < ENTRY_MAX; i++) {
            const Entry& entry = mEntries[i];
            if (entry.mTableId == tableId && entry.mKind == kind) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            index = mNext;
            mNext = (mNext + 1) % ENTRY_MAX;
            Entry& entry = mEntries[index];
            entry.mTableId = tableId;
            entry.mKind = kind;
            Inventory::CandidateList& result = entry.mList;
            const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(tableId);
            for (unsigned int i = 0; i < boxParam->mItemNum; i++) {
                const db::TBItemTable& entry = boxParam->mItems[i];
                if (entry.mRate > 0.0f && entry.mItem.mItemId > 0) {
                    Inventory::CandidateList items;
                    if (Inventory::instance_->GetRandomDropItemList(items, entry.mItem.mItemId, entry.mItem.mNum,
                                                                      fromTreasureBox)) {
                        for (unsigned int j = 0; j < items.size(); j++) {
                            if (!result.full()) {
                                result.push_back(items[j]);
                                result.back().mRate = MAX(entry.mRate / items.size(), 1.0f);
                            }
                        }
                    }
                }
            }
            if (itemId > 0) {
                for (Inventory::IdWait* it = entry.mList.begin(); it != entry.mList.end();) {
                    if (kind != DropItem::GetEffectNo(it->mId)) {
                        entry.mList.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
        }
        if (index >= 0) {
            list.clear();
            const Entry& entry = mEntries[index];
            for (unsigned int i = 0; i < entry.mList.size(); i++) {
                if (!list.full()) {
                    list.push_back(entry.mList[i]);
                }
            }
        }
    }

private:
    // Throws the lists away when the map has changed, because the items depend on it.
    void CheckMap() {
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
            MapTask* map = GameTask::instance_->GetCurrentMap();
            if (mMapType != map->GetMapType() || mMapId != map->GetMapId() || mMapSubId != map->GetMapSubId()) {
                mMapType = map->GetMapType();
                mMapId = map->GetMapId();
                mMapSubId = map->GetMapSubId();
                for (int i = 0; i < ENTRY_MAX; i++) {
                    mEntries[i].Clear();
                }
            }
        }
    }



    Entry mEntries[ENTRY_MAX];  // +0x48
    int mNext;                  // +0xD8D8, the entry to replace next
    int mMapType;               // +0xD8DC, map of the lists
    int mMapId;                 // +0xD8E0
    int mMapSubId;              // +0xD8E4
};

} // namespace gmk

#endif // GMK_ITEMSLOTTEXTCACHE_H
