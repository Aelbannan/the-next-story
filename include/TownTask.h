#pragma once
#ifndef TOWNTASK_H
#define TOWNTASK_H

#include "MapTask.h"
#include "atn/MathUtil.h"
#include "std/map.h"

class MiniMapTask;
class TownTpcLoader;

// MAP_TYPE_TOWN. The town is divided into blocks with a map each; only the blocks around the position are loaded.
// sizeof 0x268 (allocation in MapTask::SetTask), primary vtable 0x807978C8.
// The names of the members are descriptive, unless a comment says something else.
class TownTask : public MapTask {
public:
    // Numbers of blocks (y * width + x), ended by -1. The name is in LastWorld_tools.rso.
    struct VisibleSet {
        VisibleSet() {
            for (int i = 0; i < 9; i++) {
                mCells[i] = -1;
            }
        }

        int mCells[9];  // +0x00
    };

    // One loaded block, sizeof 0x14. The name is in LastWorld_tools.rso.
    struct Block {
        Block() : mX(-1), mY(-1), mMap(0), mLoader(0) {}

        int mActive;             // +0x00
        int mX;                  // +0x04
        int mY;                  // +0x08
        MapTask* mMap;           // +0x0C
        TownTpcLoader* mLoader;  // +0x10, npcs of the block
    };

    static TownTask* SetTask(atn::Task* parent, const char* fileName);  // removed by the linker, see the source

    TownTask(atn::Task* parent, const char* fileName);         // removed by the linker, see the source
    TownTask(atn::Task* parent, int type, int id, int subId);  // 0x805B6C60
    virtual ~TownTask();                                       // slot 0, 0x805B6EB0
    virtual bool Query();                                      // slot 1, 0x805B7220
    virtual void Execute();                                    // slot 2, 0x805B739C
    virtual void Draw();                                       // slot 3, 0x805B7B24

    static TownTask* GetInstance() { return instance_; }  // 0x803830A0

    // 0x805B7B08, name descriptive: starts to load around the position
    void StartLoad(atn::Vector3 position);
    void ReadTownFile();                                             // 0x805B7B28, name descriptive: reads the map file
    // 0x805B8114, name descriptive: block at a position
    void GetBlockIndex(const atn::Vector3& position, int* x, int* y);
    atn::Vector3 GetBlockCenter(int x, int y) const;                 // 0x805B81F4, name from LastWorld_tools.rso
    // 0x805B8280, name descriptive: blocks to load around a block
    VisibleSet GetVisibleBlocks(int x, int y, int first);
    void UpdateBlocks(int first);                     // 0x805B8DB8, name descriptive: loads and deletes blocks
    int IsBlockReady(const atn::Vector3& position);   // 0x805B96AC, name descriptive: is the map at the position ready

    static TownTask* instance_;  // 0x8087FA20, name from LastWorld_tools.rso

    atn::MindowsScopePtr mTownMindows;    // +0x11C, folder "Town" of the debug menu
    int mIsMapRead;                       // +0x120, 1 once the map file is read
    int mIsFirst;                         // +0x124, 1 until the first blocks are created
    int mIsWaiting;                          // +0x128, set by the constructor of GameScene: waits for StartLoad
    int mWaitFrame;                       // +0x12C, frames until the blocks follow the position
    int mPositionKind;                    // +0x130, 0: target of the camera, 1: its position
    float mBlockSize;                     // +0x134, word SIZE
    int mWidth;                           // +0x138, blocks in a row
    int mHeight;                          // +0x13C, rows
    atn::Vector3 mOrigin;                 // +0x140, word ORIGIN
    std::string mPattern;                 // +0x14C, word PATTERN: name of the map of a block
    std::string mPath;                    // +0x158, word MAPS
    float mBlockScale;                    // +0x164, the active block changes outside of this part of its size
    atn::Vector3 mPosition;               // +0x168
    int mBlockX;                          // +0x174, active block
    int mBlockY;                          // +0x178
    Block mBlocks[9];                     // +0x17C
    std::map<int, VisibleSet> mVisible;   // +0x230, word BLOCKVIS: blocks to load for a block
    std::map<int, VisibleSet> mShow;      // +0x240, word BLOCKSHOW: blocks to draw for a block
    int mLoadWidth;                       // +0x250, debug menu "Width"
    int mLoadHeight;                      // +0x254, debug menu "Height"
    MiniMapTask* mMiniMap;                // +0x258, created by MiniMapTask::SetTask
    std::vector<int> mUnk25C;             // +0x25C, never filled here; the type is unknown

    // Not used in the game. That an inline member fills the list shows in GameScene.cpp, where push_back of vector<int>
    // comes in front of the other templates that LoadScene uses. The name is descriptive.
    void AddUnk25C(int value) { mUnk25C.push_back(value); }

    // Inlined functions; the names are descriptive.
    // Is the position in the block, made larger by the scale.
    bool IsInBlock(int x, int y, float scale) const {
        float minX = mBlockSize * (x - (scale - 1.0f) / 2.0f) + mOrigin.x;
        float minZ = mBlockSize * (y - (scale - 1.0f) / 2.0f) + mOrigin.z;
        float maxX = mBlockSize * scale + minX;
        float maxZ = mBlockSize * scale + minZ;
        if (mPosition.x >= minX && mPosition.x <= maxX && mPosition.z >= minZ && mPosition.z <= maxZ) {
            return true;
        }
        return false;
    }
};

#endif  // TOWNTASK_H
