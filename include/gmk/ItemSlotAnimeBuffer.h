#ifndef GMK_ITEMSLOTANIMEBUFFER_H
#define GMK_ITEMSLOTANIMEBUFFER_H

#include "gmk/ItemSlotAnime.h"
#include "gmk/RecycleBuffer.h"

namespace gmk {

class ItemSlotAnimeBuffer;
// Layouts for all item slots, sizeof 0x58 (allocation in ItemSlot::Create).
class ItemSlotAnimeBuffer : public RecycleBuffer<ItemSlotAnime> {
public:
    static ItemSlotAnimeBuffer* instance_;  // 0x8087F4F8, name descriptive as in the sister classes

    explicit ItemSlotAnimeBuffer(atn::Task* parent) : RecycleBuffer<ItemSlotAnime>(parent) {}
    virtual ~ItemSlotAnimeBuffer() {
        ClearEntries();
        instance_ = 0;
    }
    // Inlined in the destructor, the name is descriptive.
    void ClearEntries() {
        for (unsigned int i = 0; i < mCount; i++) {
            mEntries[i].Clear();
        }
    }
    virtual bool Query() {
        return !IsLoading();
    }

    // Inlined in ItemSlot::Create, like Load.
    static void SetTask(atn::Task* parent) {
        if (instance_ == 0) {
            instance_ = new (MEMORY_TAG_1, "", "", 0) ItemSlotAnimeBuffer(parent);
        }
    }

    // Loads the layouts. The name is descriptive.
    void Load() {
        for (unsigned int i = 0; i < mCount; i++) {
            ItemSlotAnime& anime = mEntries[i];
            anime.mBase = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_base.d2b");
            for (int j = 0; j < 3; j++) {
                anime.mSlotH.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_h.d2b"));
                anime.mSlotL.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_l.d2b"));
            }
            anime.mSlotOk.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_ok.d2b"));
            anime.mSlotOk.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_ok_rare.d2b"));
            anime.mItemPop.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_item_pop.d2b"));
            anime.mItemPop.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_item_pop_rare.d2b"));
            anime.mSlotRare = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_rare.d2b");
            for (int j = 0; j < anime.mSlotH.size(); j++) {
                anime.mAll.Add(anime.mSlotH[j]);
                anime.mAll.Add(anime.mSlotL[j]);
            }
            anime.mAll.Add(anime.mBase);
            for (int j = 0; j < anime.mSlotOk.size(); j++) {
                anime.mAll.Add(anime.mSlotOk[j]);
            }
            for (int j = 0; j < anime.mItemPop.size(); j++) {
                anime.mAll.Add(anime.mItemPop[j]);
            }
            anime.mAll.Add(anime.mSlotRare);
            anime.mAll.SetTaskPause(1);
        }
    }

    // Inlined in 0x8044E1BC, the name is descriptive.
    int IsLoading() {
        for (unsigned int i = 0; i < mCount; i++) {
            if (!mEntries[i].IsQueried()) {
                return 1;
            }
        }
        for (unsigned int i = 0; i < mCount; i++) {
            ItemSlotAnime& anime = mEntries[i];
            anime.mAll.SetTaskPause(0);
            anime.mAll.FreezeTask();
            anime.mAll.SetLoop(0);
            anime.mAll.SetPlaying(1);
            anime.mSlotH.SetLoop(1);
            anime.mSlotL.SetLoop(1);
            anime.mSlotRare->SetLoop(1);
        }
        return 0;
    }

private:
    unsigned int mUnk54;  // +0x54, never used
};

} // namespace gmk

#endif // GMK_ITEMSLOTANIMEBUFFER_H
