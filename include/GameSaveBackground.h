#pragma once
#ifndef GAMESAVEBACKGROUND_H
#define GAMESAVEBACKGROUND_H

#include "GameSaveLoadBackgroundCommon.h"
#include "GameSystemSaveData.h"

struct GameSaveWriteBuffer;

// sizeof 0x1A0. Constructor inlined in SetTask (0x803B8C6C), destructor 0x803B8FE8, vtable 0x8078B5A8.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
class GameSaveBackground : public GameSaveLoadBackgroundCommon {
public:
    explicit GameSaveBackground(atn::Task* parent)
        : GameSaveLoadBackgroundCommon(parent), mBuffer(0), mSlot(-1), mWriteInfo(false) {
        mIsSave = true;
    }
    virtual ~GameSaveBackground();  // slot 0, 0x803B8FE8
    virtual bool Query();           // slot 1, 0x803B8D10
    virtual void Execute();         // slot 2, 0x803B8D3C

    static GameSaveBackground* SetTask(atn::Task* parent);  // 0x803B8C6C

    // Both names are from LastWorld_tools.rso, matched by their parameters.
    void Start(const GameSaveWriteBuffer& buffer, int slot, int hideLoading);               // 0x803B8E60
    // 0x803B8F50
    void Start(const char* name, const signed char* buffer, unsigned int size, int offset, int hideLoading);

    void SetWriteInfo(bool write) { mWriteInfo = write; }  // inlined in MP::SaveLoad::Execute, the name is descriptive

private:
    const signed char* mBuffer;   // +0x158, data to write
    int mSlot;                    // +0x15C, slot that is written, -1 for none
    bool mWriteInfo;              // +0x160, the file information follows after the slot
    unsigned char mUnk161[0x1F];  // +0x161, never used
    GameSystemSaveData mSystemSaveData;  // +0x180, start of the save file, 32 byte aligned
    // Not on the Wii: mSystemSaveData in the byte order of the file. The next save goes on with the flags of the other.
    GameSystemSaveData mSystemSaveFile;
};

#endif  // GAMESAVEBACKGROUND_H
