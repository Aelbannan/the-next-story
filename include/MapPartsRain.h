#pragma once
#ifndef MAPPARTSRAIN_H
#define MAPPARTSRAIN_H

#include "MapPartsBase.h"
#include "atn/Csv.h"
#include "atn/Rain.h"

// Rain of a map area; also created by gmk::RainDrops. sizeof 0xB8 (allocation in 0x8049CDBC),
// primary vtable 0x807906E8.
class MapPartsRain : public MapPartsBase {
public:
    static MapPartsRain* SetTask(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049CDBC

    MapPartsRain(atn::Task* parent, int type, atn::CsvTab& csv);  // 0x8049CE40
    virtual ~MapPartsRain();                                      // slot 0, 0x8049D1BC
    virtual bool Query();                                         // slot 1, 0x8049D22C
    virtual void Execute();                                       // slot 2, 0x8049D234
    virtual void Draw();                                          // slot 3, 0x8049D24C
    virtual void SetMindows(atn::MindowsFolder* folder);          // slot 5, 0x8049D1B4

    // Weak at 0x804948D8, name descriptive; inlined in MapTask::Query.
    void CreateDrops() {
        if (mEnabled != 0) {
            mRain.CreateDrops();
        }
    }

    // Mixes two rains into this one; name descriptive.
    void Blend(const MapPartsRain* from, const MapPartsRain* to, float rate);  // 0x8049D1A4

    int mEnabled;     // +0x50
    atn::Rain mRain;  // +0x54
};

#endif  // MAPPARTSRAIN_H
