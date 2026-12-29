#pragma once
#ifndef GMK_FALLINGTOWER_H
#define GMK_FALLINGTOWER_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "atn/static_string.h"

namespace gmk {

// sizeof 0x5E0 (allocation in FallingTower::SetTask). Vtable 0x8078D6E8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class FallingTower : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0, STATE_STAND = 1, STATE_FALL_REQUEST = 2, STATE_FALL = 3, STATE_SPLASH = 4, STATE_FALLEN = 5
    };
    // A sine wave of the swaying. sizeof 0x0C. The name is descriptive.
    struct Wave {
        Wave() : mAmplitude(0.0f), mPeriod(1.0f), mPhase(0.0f) {}

        float Calc(float time) const;

        float mAmplitude;  // +0x00, 0, csv WAVE
        float mPeriod;     // +0x04, 1, csv WAVE
        float mPhase;      // +0x08, 0, csv WAVE
    };

    FallingTower(atn::Task* parent, int id, int no);  // 0x8040FB44
    virtual ~FallingTower();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetGimmickState(int state);

    static FallingTower* SetTask(atn::Task* parent, int id, int no);  // 0x8040FAC0

private:
    void ChangeWave(int from, int to);
    void UpdateWave();

    atn::Model mModel;                           // +0xF4
    atn::ColliObject mColli;                     // +0x4C4
    atn::EfpFile mEfp;                           // +0x54C
    int mFallFrame;                              // +0x558
    int mSplashFrame;                            // +0x55C
    int mFallTime;                               // +0x560, csv SPLASH
    int mSplashTime;                             // +0x564, csv SPLASH
    atn::static_string<32, char> mMatAlphaName;  // +0x568, csv MATALPHA
    float mMatAlphaValue;                        // +0x588, 1, csv MATALPHA
    float mWaveBlend[2];                         // +0x58C
    Wave mWave[2][2];                            // +0x594
    unsigned char mUnk5C4[8];                    // +0x5C4, never used
    float mWaveTime;                             // +0x5CC
    float mBlendStart;                           // +0x5D0
    float mBlendTime;                            // +0x5D4
    Wave* mWaveTo;                               // +0x5D8, points to an element of mWave
    Wave* mWaveFrom;                             // +0x5DC, points to an element of mWave
};

}  // namespace gmk

#endif  // GMK_FALLINGTOWER_H
