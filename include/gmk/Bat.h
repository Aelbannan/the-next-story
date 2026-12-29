#pragma once
#ifndef GMK_BAT_H
#define GMK_BAT_H

#include "GimmickCommon.h"
#include "atn/SimpleArray.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x110 (allocation in Bat::SetTask). Vtable 0x8078D1F8.
// Group of bats that fly up together.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Bat : public GimmickCommon {
public:
    // sizeof 0x42C. Constructor 0x80403B58, destructor 0x80402A40.
    struct Unit {
        // Values of mState. Names descriptive, from mFunc.
        enum { STATE_WAIT = 1, STATE_FIRST_FLIGHT = 2, STATE_SECOND_FLIGHT = 3, STATE_GONE = 4 };
        Unit() : mModel(8, 32) {}

        void (Bat::*mFunc)(int);      // +0x00
        unsigned int mState;          // +0x0C
        atn::Model mModel;            // +0x10
        atn::Vector3 mOffset;         // +0x3E0
        atn::Vector3 mRotation;       // +0x3EC
        atn::Vector3 mStartOffset;    // +0x3F8
        atn::Vector3 mEndVector;      // +0x404
        atn::Vector3 mControlVector;  // +0x410
        float mHeightRand;            // +0x41C
        float mAngleRand;             // +0x420
        float mRateStep;              // +0x424
        float mRate;                  // +0x428
    };

    Bat(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mStartDelay(10), mStartTimer(0), mPoint(point) {
        mPosition = point->mPosition;
        mRotation.y = point->mRotationY;
    }
    virtual ~Bat();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();
    virtual int ScriptTrigger(ScriptParam* param);

    static Bat* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80402978

private:
    // Inlined in Bat::Query; the name is descriptive.
    bool IsLoading() {
        if (CheckCommonState() != 0) {
            return true;
        }
        for (int i = 0; i < mNum; i++) {
            if (mUnits[i].mModel.IsLoading() != 0) {
                return true;
            }
        }
        return false;
    }
    void Reset();
    void UpdateModel(int index);  // inlined in Bat::Reset, the name is descriptive
    void UpdateEnd(int index);  // 0x80403BF4, name descriptive: STATE_GONE, after the second flight; empty
    void UpdateWait(int index);
    void UpdateFirstFlight(int index);
    void StartNext(int index);  // inlined in Bat::UpdateFirstFlight, the name is descriptive
    void UpdateSecondFlight(int index);
    void CalcFlight(int index);

    int mNum;                        // +0xF4
    unsigned char mIsStarted;        // +0xF8
    int mStartDelay;                 // +0xFC, 10
    int mStartTimer;                 // +0x100
    const gs::GimmickPoint* mPoint;  // +0x104
    atn::SimpleArray<Unit> mUnits;   // +0x108
};

}  // namespace gmk

#endif  // GMK_BAT_H
