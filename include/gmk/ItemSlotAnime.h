#ifndef GMK_ITEMSLOTANIME_H
#define GMK_ITEMSLOTANIME_H

#include "atn/D2A_TaskInstance.h"
#include "atn/TaskGroup.h"

namespace gmk {

// Layouts of an item slot, sizeof 0x84. The class name is in the type information of RecycleBuffer, the names of the
// members follow from the files that ItemSlot::Create loads.
struct ItemSlotAnime {
    ItemSlotAnime() : mBase(0), mSlotRare(0) {}  // 0x8044E198
    ~ItemSlotAnime() {}                          // 0x8044E158

    void Clear() {
        mBase = 0;
        mSlotH.clear();
        mSlotL.clear();
        mSlotOk.clear();
        mItemPop.clear();
        mSlotRare = 0;
        mAll.clear();
    }

    // Inlined in ItemSlot::IsLoading, the name is descriptive.
    int IsQueried() {
        for (atn::D2A_TaskInstance** it = mAll.begin(); it != mAll.end(); ++it) {
            if (*it != 0 && !(*it)->IsQueriedTask()) {
                return 0;
            }
        }
        return 1;
    }

    atn::D2A_TaskInstance* mBase;      // +0x00, ui_slot_base.d2b
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 3> mSlotH;  // +0x04, ui_slot_h.d2b
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 3> mSlotL;  // +0x14, ui_slot_l.d2b
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 2> mSlotOk;  // +0x24, ui_slot_ok.d2b and ui_slot_ok_rare.d2b
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 2> mItemPop;  // +0x30, ui_item_pop.d2b and ui_item_pop_rare.d2b
    atn::D2A_TaskInstance* mSlotRare;  // +0x3C, ui_slot_rare.d2b
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 16> mAll;  // +0x40, all of the above
};

} // namespace gmk

#endif // GMK_ITEMSLOTANIME_H
