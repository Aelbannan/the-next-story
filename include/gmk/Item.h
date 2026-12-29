#pragma once
#ifndef GMK_ITEM_H
#define GMK_ITEM_H

#include "gmk/DropItem.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// Item placed on the map: owns a gmk::DropItem and brings it back after a while.
// sizeof 0x100 (allocation in 0x803FBFA8). Vtable 0x8078CF30.
class Item : public GimmickCommon {
public:
    Item(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mDropItem(0), mPoint(point), mTimer(0) {
        mState = 0;
        mDropItem = DropItem::SetTask(this, 18000, mNo + 8000);
        mDropItem->SetTaskPause(1);
        mDropItem->SetPosition(mPoint->mPosition);
        mDropItem->SetRotation(atn::Vector3(0.0f, mPoint->mRotationY, 0.0f));
        mDropItem->Slot24(mPoint->mIntParams[0], 0);
        mDropItem->mFallToGround = 0;
    }
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);
    virtual bool IsActive();

    static Item* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803FBFA8

    void SetupDropItem();
    void SetTargeted();
    DropItem* GetDropItem() { return mDropItem; }  // inlined in MP::Manager2::RemoveLeftPlayers, name descriptive

private:
    DropItem* mDropItem;             // +0xF4, child task
    const gs::GimmickPoint* mPoint;  // +0xF8
    int mTimer;                      // +0xFC, frames until the item comes back
};

}  // namespace gmk

#endif  // GMK_ITEM_H
