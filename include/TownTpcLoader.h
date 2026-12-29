#pragma once
#ifndef TOWNTPCLOADER_H
#define TOWNTPCLOADER_H

#include "atn/Task.h"
#include "atn/static_vector.h"

class CharaTask;
class MapTask;

// Creates the npcs of one block of the town and deletes them with it. sizeof 0x160, primary vtable 0x80797928.
class TownTpcLoader : public atn::Task {
public:
    // Allocates and constructs the task; returns 0 without a parent. The npcs wait for the map if there is one.
    static TownTpcLoader* SetTask(atn::Task* parent, int x, int y, MapTask* map);  // 0x805B9B0C

    // Inlined in SetTask.
    TownTpcLoader(atn::Task* parent, int x, int y, MapTask* map)
        : atn::Task(parent), mBlockX(x), mBlockY(y), mStep(0), mMap(map) {}
    virtual ~TownTpcLoader();  // slot 0, 0x805B9E74
    virtual bool Query();      // slot 1, 0x805B9BA8

    void DeleteNpcs();  // 0x805B9D5C, name descriptive: deletes the npcs and this task

    atn::static_vector<CharaTask*, 64> mCharas;  // +0x048
    int mBlockX;                                 // +0x14C
    int mBlockY;                                 // +0x150
    int mStep;                                   // +0x154: 1 creates the npcs, 2 waits for them
    MapTask* mMap;                               // +0x158
    unsigned char mUnk15C[4];                    // +0x15C, never used
};

#endif  // TOWNTPCLOADER_H
