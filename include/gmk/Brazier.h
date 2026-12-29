#pragma once
#ifndef GMK_BRAZIER_H
#define GMK_BRAZIER_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x970 (allocation in Brazier::SetTask). Vtable 0x8078D328.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Brazier : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,          // Execute calls Start
        STATE_SET = 1,
        STATE_ROLL_REQUEST = 2,
        STATE_ROLL_START = 3,
        STATE_ROLL = 4,
        STATE_CRUSHED = 5,
        STATE_SET_SCENE = 6      // as STATE_SET, if the first number of the scene point is set
    };
    Brazier(atn::Task* parent, int id, int no);  // 0x804068B8
    virtual ~Brazier();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int Damaged(GimmickDamageParam* param);
    virtual bool IsActive();

    static Brazier* SetTask(atn::Task* parent, int id, int no);  // 0x80406754
    static Brazier* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x804067D8

private:
    bool CheckCrush();  // inlined in Execute, descriptive name
    void UpdateRoll();
    bool CanReset();

    atn::Model mModel;               // +0xF4
    atn::Model mModelCrush;          // +0x4C4
    atn::ColliObject mColli;         // +0x894
    atn::EfpFile mEfp;               // +0x91C
    atn::EfpFile mEfpRoll;           // +0x928
    atn::EfpFile mEfpCrush;          // +0x934
    atn::SoundHandle mRollSound;     // +0x940
    atn::Vector3 mRollDirection;     // +0x944
    float mRollSpeed;                // +0x950, csv PARAM
    float mRadius;                   // +0x954, csv PARAM
    int mExplodeSkill;               // +0x958, csv PARAM
    int mResetTime;                  // +0x95C, csv PARAM
    int mResetTimer;                 // +0x960
    const gs::GimmickPoint* mPoint;  // +0x964, only set by the SetTask that takes a point
    int mIsEnabled;                  // +0x968
    unsigned char mUnk96C[4];        // +0x96C, never used
};

}  // namespace gmk

#endif  // GMK_BRAZIER_H
