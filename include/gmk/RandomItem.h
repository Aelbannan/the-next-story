#pragma once
#ifndef GMK_RANDOMITEM_H
#define GMK_RANDOMITEM_H

#include "GimmickCommon.h"
#include "atn/ColliUtil.h"
#include "atn/EfpFile.h"
#include "atn/MatrixUtil.h"
#include "atn/SimpleVector.h"
#include "atn/static_vector.h"
#include "gmk/ItemSlot.h"
#include "gs/ScenePoint.h"

namespace gmk {

// sizeof 0x268 (allocation in RandomItem::SetTask). Vtable 0x8078EE40.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class RandomItem : public GimmickCommon {
public:
    // Values of mItemState. Names descriptive.
    enum {
        ITEM_STATE_NONE = 0,
        ITEM_STATE_WAIT = 1,
        ITEM_STATE_UNSEEN = 2,
        ITEM_STATE_FOUND = 3,   // can be taken
        ITEM_STATE_OVER = 4
    };
    // Reached only through a pointer or stored in a list; the real type is unknown.
    struct Unk12C;

    // Box on the ground, a line LOC of the file, sizeof 0x1C. Constructor 0x804345E0. The name is descriptive.
    struct LocBox {
        atn::Vector3 mPosition;  // +0x00, middle of the bottom
        float mRotation;         // +0x0C, radians
        atn::Vector3 mHalfSize;  // +0x10
    };

    // Area in which items appear, a line ITEM of the file, sizeof 0x830. Constructor 0x804345C8, destructor 0x80432E50.
    // The name is descriptive.
    struct ItemArea {
        int mNo;                           // +0x00, number that the lines LOC name, csv ITEM
        int mTableType;                    // +0x04, type of the RandomItemTable, csv ITEM
        atn::SimpleVector<LocBox> mBoxes;  // +0x08
        atn::static_vector<const gs::MovePoint*, 512> mMovePoints;  // +0x14, the points of the scene that are in it
        float mAppearDistance;             // +0x818, greatest distance of the item from the player, csv ITEM
        int mAppearTime;                   // +0x81C, frames until the item appears, csv ITEM
        int mAppearTimeRand;               // +0x820, greatest number of frames added by chance, csv ITEM
        int mVisibleTime;                  // +0x824, frames in which it can be seen, csv ITEM
        int mTakeTime;                     // +0x828, frames in which it can be taken, csv ITEM
        int mTakeTimeSub;                  // +0x82C, less frames for each item that was taken, csv ITEM
    };

    RandomItem(atn::Task* parent, int id, int no);  // 0x80432D74
    virtual ~RandomItem();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static RandomItem* SetTask(atn::Task* parent, int id, int no);  // 0x80432CF0

    int HasUnseenItem() const;  // 0x80435CBC, name descriptive: is there an item that the player has not seen yet

private:
    void FindPlayerArea();        // 0x8043465C, name descriptive: looks for the area that the player is in
    void UpdateItem();            // 0x804348C4, name descriptive: one frame of the item
    void SetState(int state);     // 0x80435684, name descriptive: sets mItemState
    int ChoosePoint();            // 0x80435908, name descriptive: chooses the point of the item, 0 if there is none

    atn::EfpFile mEfp;                  // +0xF4, EFP
    atn::EfpFile mEfpItem;              // +0x100, EFP_ITEM
    atn::EfpFile mEfpGet;               // +0x10C, EFP_GET
    int mPrevCameraMode;                // +0x118, mode of the camera in the last frame
    int mItemState;                     // +0x11C, ITEM_STATE_
    float mItemRadius;                  // +0x120, 10, radius of the item, csv DROP
    int mMessageNo;                     // +0x124, number of the first of four texts of the scene, csv DROP
    int mDrawDebug;                     // +0x128, draws the areas and the item
    atn::SimpleVector<Unk12C> mUnk12C;  // +0x12C, never used
    atn::SimpleVector<ItemArea> mAreas;   // +0x138
    ItemArea* mArea;                    // +0x144, the area that the player is in
    int mAppearTimer;                   // +0x148, frames left of mAppearTime
    int mVisibleTimer;                  // +0x14C, frames left of mVisibleTime
    int mTakeTimer;                     // +0x150, frames left of mTakeTime
    atn::Vector3 mItemPosition;         // +0x154
    int mTakenNum;                      // +0x160, items that were taken one after the other
    int mTakenNumMax;                   // +0x164, 5, the most of them
    int mHasItem;                       // +0x168, is there an item at mItemPosition
    ItemSlot mItemSlot;                 // +0x16C
    int mGiveItem;                      // +0x260, the item of mItemSlot is still to be given
    unsigned char mUnk264[4];           // +0x264, never used
};

}  // namespace gmk

#endif  // GMK_RANDOMITEM_H
