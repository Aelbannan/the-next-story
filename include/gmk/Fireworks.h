#pragma once
#ifndef GMK_FIREWORKS_H
#define GMK_FIREWORKS_H

#include "GimmickCommon.h"
#include "atn/CoverageMap.h"
#include "atn/EfpFile.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

namespace gmk {

// sizeof 0x330 (allocation in Fireworks::SetTask). Vtable 0x8078DE58.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class Fireworks : public GimmickCommon {
public:
    // Light of an effect, a line EFPLIGHT of the file. sizeof 0x0C. The name is descriptive.
    struct EfpLight {
        EfpLight() : mDelay(0), mDuration(30), mSize(2500.0f) {}

        int mDelay;     // +0x00, 0
        int mDuration;  // +0x04, 30
        float mSize;    // +0x08, 2500
    };

    Fireworks(atn::Task* parent, int id, int no);  // 0x8041CDD8
    virtual ~Fireworks();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);

    static Fireworks* SetTask(atn::Task* parent, int id, int no);  // 0x8041CD54

private:
    atn::EfpFile mEfp[6];                     // +0xF4
    atn::static_string<32, char> mSe[6];      // +0x13C
    float mExplodeOffsetX;                    // +0x1FC, csv EXPLODE
    float mExplodeOffsetY;                    // +0x200, csv EXPLODE
    float mExplodeOffsetZ;                    // +0x204, csv EXPLODE
    float mExplodeRangeX;                     // +0x208, csv EXPLODE
    float mExplodeRangeY;                     // +0x20C, csv EXPLODE
    float mExplodeRangeZ;                     // +0x210, csv EXPLODE
    int mExplodeDelay;                        // +0x214, 60, csv EXPLODE
    int mExplodeTimer;                        // +0x218
    int mLaunchNum;                           // +0x21C, -1, csv LAUNCH
    int mLaunchCount;                         // +0x220
    int mLaunchInterval;                      // +0x224, 300, csv LAUNCH
    int mLaunchIntervalRand;                  // +0x228, csv LAUNCH
    int mLaunchTimer;                         // +0x22C
    EfpLight mEfpLight[6];                    // +0x230
    atn::static_vector<EfpLight, 8> mLights;  // +0x278, csv EFPLIGHT
    atn::CoverageMap mLight;                  // +0x2DC
    unsigned char mUnk32C[4];                 // +0x32C, never used
};

}  // namespace gmk

#endif  // GMK_FIREWORKS_H
