#pragma once
#ifndef GMK_WINDYITEM_H
#define GMK_WINDYITEM_H

#include "GimmickCommon.h"
#include "atn/MathConstant.h"
#include "atn/NaturalCubicCurve.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/ColliBox.h"
#include "atn/Matrix3x4.h"
#include "atn/static_vector.h"
#include "gmk/ItemSlot.h"

namespace gmk {

// sizeof 0xF28 (allocation in WindyItem::SetTask). Vtable 0x8078EF70.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class WindyItem : public GimmickCommon {
public:
    // Values of mCatchState. Names descriptive.
    enum {
        CATCH_START = 0,  // motion before the hand closes
        CATCH_HOLD = 1,
        CATCH_NONE = 2
    };
    // Box that the wind blows through, a line LOC of the file, sizeof 0x64. The names are descriptive.
    struct WindBox {
        WindBox()
            : mPosition(0.0f, 0.0f, 0.0f),
              mRotation(0.0f),
              mDirection(0.0f, 0.0f, 0.0f),
              mWidth(0.0f),
              mHeight(0.0f),
              mDepth(0.0f) {}

        void Update();  // direction and mBound from the values of the file

        atn::Vector3 mPosition;     // +0x00, middle of the front side, at the bottom
        float mRotation;            // +0x0C, radians
        atn::Vector3 mDirection;    // +0x10
        float mWidth;               // +0x1C
        float mHeight;              // +0x20
        float mDepth;               // +0x24
        atn::Box mBound;            // +0x28
    };

    // Item that flies in the wind, sizeof 0x188. Constructor 0x80437054, destructor 0x8043711C (both weak).
    // The name is descriptive.
    struct FlyingItem {
        // Values of mState. Names descriptive.
        enum { STATE_FREE = 0, STATE_WAIT = 1, STATE_FLY = 2, STATE_SHOW_ITEM = 3, STATE_END = 4 };
        FlyingItem()
            : mState(STATE_FREE), mMatrix(atn::constant::MTX34_IDENTITY), mPathRate(0.0f), mPathRateStep(0.0f),
              mWaitTimer(0), mWindBox(0) {}

        int mState;                    // +0x00, STATE_
        atn::Matrix3x4 mMatrix;        // +0x04
        atn::NaturalCubicCurve mPath;  // +0x34
        float mPathRate;               // +0x84, part of the way, 0 to 1
        float mPathRateStep;           // +0x88, its change in one frame
        int mWaitTimer;                // +0x8C, frames to wait
        ItemSlot mItemSlot;            // +0x90
        WindBox* mWindBox;             // +0x184
    };

    WindyItem(atn::Task* parent, int id, int no);  // 0x80436EB8
    virtual ~WindyItem();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static WindyItem* SetTask(atn::Task* parent, int id, int no);  // 0x80436E34
    int GetVisibleItemNum() const;  // 0x8043A530, name descriptive: number of items that the player can see

private:
    void ResetTimer();             // inlined; time until the next wind
    void ClearUnit(FlyingItem& unit);  // inlined
    // Both are inlined in Execute, the names are descriptive.
    void ClearUnits();
    void UpdateUnits();
    void StartGust();  // 0x804392C0, name descriptive: starts one gust and its items
    void StartUnit(FlyingItem* unit);    // 0x80439574, name descriptive: starts one item
    void UpdateUnit(FlyingItem* unit);   // 0x8043A08C, name descriptive: one frame of an item

    atn::static_vector<WindBox, 4> mLoc;    // +0xF4
    FlyingItem mUnits[8];      // +0x288
    int mUnitNum;              // +0xEC8, items in use
    int mGustItemNum;          // +0xECC, 5, csv PARAM
    int mCatchState;           // +0xED0, 2, CATCH_, state of the catch
    int mCatchIndex;           // +0xED4, -1, item that is caught
    int mGustTimer;            // +0xED8, frames until the next gust
    int mGustInterval;         // +0xEDC, 300, csv PARAM
    int mGustIntervalAdd;      // +0xEE0, 90, csv PARAM
    int mCatchNum;             // +0xEE4, items caught in this wind
    int mCatchNumMax;          // +0xEE8, 5, csv PARAM
    int mWindTimer;            // +0xEEC, frames that the wind still blows
    int mWindTime;             // +0xEF0, 1500, csv PARAM
    float mItemRadius;         // +0xEF4, 10, radius of an item, csv PARAM
    WindBox* mWindBox;         // +0xEF8, the box that the player is in
    int mWindWaitTimer;        // +0xEFC, frames until the wind blows
    int mWindWaitTime;         // +0xF00, 300, csv PARAM
    int mWindWaitTimeRand;     // +0xF04, 10, csv PARAM
    int mDrawDebug;            // +0xF08, draws the boxes and the ways
    atn::EfpFile mEfp;         // +0xF0C
    atn::EffFile mEff;         // +0xF18
    unsigned char mUnkF24[4];  // +0xF24, never used
};

}  // namespace gmk

#endif  // GMK_WINDYITEM_H
