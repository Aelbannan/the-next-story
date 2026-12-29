#pragma once
#ifndef GMK_DROPITEM_H
#define GMK_DROPITEM_H

#include "GimmickCommon.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "gmk/ItemSlotAnime.h"
#include "gmk/ItemSlot.h"

namespace db {
struct Item;
}

namespace gmk {

// Item lying on the ground. sizeof 0x2A8 (allocation in DropItem::SetTask). Vtable 0x8078D458.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class DropItem : public GimmickCommon {
public:
    DropItem(atn::Task* parent, int id, int no);  // 0x80409438
    virtual bool Query();                         // 0x804095F0
    virtual void Execute();                       // 0x804096D4
    virtual void Draw();                          // 0x8040A32C
    virtual bool IsLoadingResource();             // 0x8040A994
    virtual void ParseFile();                     // 0x8040AA10
    virtual int ScriptTrigger(ScriptParam* param);  // 0x8040AB64
    // 0x803FB788, weak: can it be taken
    virtual bool IsActive() { return IsDropped() && mKindNo >= 0; }
    virtual void Slot24(int treasureId, int unused);  // 0x8040B1F8, sets the treasure table
    virtual void SetMindows(atn::MindowsFolder* folder) {}  // 0x8040B4B4

    static DropItem* SetTask(atn::Task* parent, int id, int no);  // 0x804093B4
    static int GetEffectNo(int itemId);  // 0x8040B394, name descriptive: number of the effect for the item

    bool IsDropped() const { return 3 <= mState && mState <= 5; }  // inlined in IsActive, the name is descriptive

private:
    enum { KIND_MAX = 7 };

    void GiveItem();  // 0x8040B200, name descriptive: gives the item to the player

    atn::EfpFile mEfp[KIND_MAX];           // +0xF4, EFP, effects by the kind of the item, csv EFP
    atn::EfpFile mEfpGet;                  // +0x148, EFP_GET
    int mTreasureTable;                    // +0x154, treasure table that the item is drawn from
    int mItemId;                           // +0x158, number of the item
    int mItemNum;                          // +0x15C, how many
    const db::Item* mItem;                 // +0x160
    float mNameAlpha;                      // +0x164, alpha of the name, 0 to 1
    int mKindNo;                           // +0x168, index in mEfp, -1; the name is descriptive
    atn::Color mColor;                     // +0x16C, of the effects
    int mShowName;                         // +0x17C, show the name of the item

public:
    int mFallToGround;             // +0x180, 1: falls to the ground

private:
    atn::Vector3 mNameOffset;      // +0x184, from mPosition to the name

public:
    int mIsMpWeapon;               // +0x190, is it a weapon that is used at once, in multiplayer
    int mTakeRequest;              // +0x194, set by gmk::Item::Operate
    int mIsTargeted;               // +0x198
    ItemSlot mItemSlot;            // +0x19C

private:
    atn::D2A_TaskInstanceGroup<atn::D2A_TaskInstance*, 2> mSlotOk;  // +0x290, ui_slot_ok.d2b and ui_slot_ok_rare.d2b

public:
    unsigned char mOwnerPlayerId;  // +0x29C, player that has it, 0xFF for none (MP::OnGimmick)
    int mPendingMessage;           // +0x2A0, number of the message that waits for its answer (MP::Manager2::OnEvent)
    unsigned char mUnk2A4[0x4];    // +0x2A4, never used
};

}  // namespace gmk

#endif  // GMK_DROPITEM_H
