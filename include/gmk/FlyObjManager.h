#pragma once
#ifndef GMK_FLYOBJMANAGER_H
#define GMK_FLYOBJMANAGER_H

#include "GimmickCommon.h"
#include "atn/ColliSphere.h"
#include "atn/SimpleArray.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x620 (allocation in FlyObjManager::SetTask). Vtable 0x8078E508.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class FlyObjManager : public GimmickCommon {
public:
    // sizeof 0x450. Constructor 0x80427730, destructor 0x80427804.
    struct Unit {
        // Values of mState. Names descriptive.
        enum { STATE_SIT = 1, STATE_FLY = 2, STATE_FALL = 3 };
        Unit();
        ~Unit();

        // Inline/helper methods; names are descriptive.
        void Reset(const atn::Vector3& pos, const atn::Vector3& vel) {
            mState = STATE_SIT;
            mPosition = pos;
            mVelocity = vel;
            mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mColli.SetFlags(atn::ColliBase::FLAG_GIMMICK);
            mColli.SetOwner(mOwner);
        }
        void Start();
        bool IsLoading() { return mModel.IsLoading() != 0; }
        atn::Vector3 GetPosition() const { return mPosition; }
        void Update();       // 0x80427870

        atn::Task* mOwner;        // +0x00
        atn::ColliSphere mColli;  // +0x04
        float mColliRadius;       // +0x50
        atn::Model mModel;        // +0x54
        atn::Vector3 mPosition;   // +0x424
        atn::Vector3 mRotation;   // +0x430
        atn::Vector3 mVelocity;   // +0x43C
        int mState;               // +0x448, STATE_
        int mFallTimer;           // +0x44C
    };

    FlyObjManager(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80427F28
    virtual ~FlyObjManager();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int Damaged(GimmickDamageParam* param);

    static FlyObjManager* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80427EB4

private:
    char mModelName[256];            // +0xF4
    char mMotionFile[2][256];        // +0x1F4
    char mMotionName[2][256];        // +0x3F4
    atn::SimpleArray<Unit> mUnits;   // +0x5F4
    int mUnitNum;                    // +0x5FC
    float mColliRadius;              // +0x600
    float mRadius;                   // +0x604
    atn::Vector3 mVelocity;          // +0x608
    const gs::GimmickPoint* mPoint;  // +0x614
    int mLoadStep;                   // +0x618
    int mFlyState;                   // +0x61C
};

}  // namespace gmk

#endif  // GMK_FLYOBJMANAGER_H
