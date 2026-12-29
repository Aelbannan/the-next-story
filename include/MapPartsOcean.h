#pragma once
#ifndef MAPPARTSOCEAN_H
#define MAPPARTSOCEAN_H

#include "MapPartsModel.h"

// Model whose nodes "joint1" and "joint2" move up and down (creator 0x8049C8DC, sizeof 0x478).
// Primary vtable 0x80790688.
class MapPartsOcean : public MapPartsModel {
public:
    // Set by the option WAVE; the names are those of the debug menu (0x8049CA9C).
    struct Wave {
        float mAmplitude;  // +0x00
        float mPeriod;     // +0x04
        float mPhase;      // +0x08: radians
    };

    static MapPartsOcean* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049C8DC

    MapPartsOcean(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049C960
    virtual ~MapPartsOcean();                                      // slot 0, 0x8049CB88
    virtual bool Query();                                          // slot 1, 0x8049CBE0
    virtual void Execute();                                        // slot 2, 0x8049CC5C
    virtual void SetMindows(atn::MindowsFolder* folder);           // slot 5, 0x8049CA9C

private:
    float mTime;       // +0x44C
    float mUnk450;     // +0x450: 15, only set by the constructor
    Wave mWaves[2];    // +0x454
    int mNodeNo[2];    // +0x46C: "joint1" and "joint2", -1 if missing
};

#endif  // MAPPARTSOCEAN_H
