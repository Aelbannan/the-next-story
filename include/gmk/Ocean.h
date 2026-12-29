#pragma once
#ifndef GMK_OCEAN_H
#define GMK_OCEAN_H

#include "GimmickCommon.h"

namespace gmk {

// sizeof 0x500 (allocation in Ocean::SetTask). Vtable 0x8078DBA8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Ocean : public GimmickCommon {
public:
    // sizeof 0x0C.
    struct Wave {
        Wave() : mAmplitude(0.0f), mPeriod(1.0f), mPhase(0.0f) {}

        // Inlined in Ocean::UpdateWave, the name is descriptive.
        float Calc(float time) const {
            float angle = atn::NormalizeAngle(mPeriod * time + mPhase);
            return mAmplitude * atn::math::Sin(angle);
        }

        float mAmplitude;  // +0x00, debug label "Amplitude", 0
        float mPeriod;     // +0x04, debug label "Period", 1
        float mPhase;      // +0x08, debug label "Phase", 0
    };

    Ocean(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no), mModel(8, 0x20), mWaveTime(0.0f) {
        mState = 0;
    }
    virtual ~Ocean();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static Ocean* SetTask(atn::Task* parent, int id, int no);  // 0x80418198

    static Ocean* GetInstance();                             // 0x80418318, name descriptive
    void UpdateWave();                                       // 0x804186D8
    atn::Vector3 GetWavePoint(atn::Vector3 position) const;  // 0x804188A0, name descriptive: the point on the waves
    static Ocean* sInstance;  // 0x8087F4B8, set by Query and cleared by the destructor; the name is inferred

private:
    atn::Model mModel;         // +0xF4
    Wave mWaves[2][2];         // +0x4C4
    unsigned char mUnk4F4[8];  // +0x4F4, never used
    float mWaveTime;           // +0x4FC
};

}  // namespace gmk

#endif  // GMK_OCEAN_H
