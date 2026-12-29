#pragma once
#ifndef GAMESAVELOADBACKGROUNDCOMMON_H
#define GAMESAVELOADBACKGROUNDCOMMON_H

#include "atn/Task.h"

// Base of GameLoadBackground and GameSaveBackground, own members end at 0x155. Constructor 0x803B80F4,
// vtable 0x8078B548. The class name is from RTTI.
// The names of the members are descriptive, unless a comment says something else.
class GameSaveLoadBackgroundCommon : public atn::Task {
public:
    explicit GameSaveLoadBackgroundCommon(atn::Task* parent);
    // Inlined in the destructor of GameLoadBackground, with a copy at 0x803B3480.
    virtual ~GameSaveLoadBackgroundCommon() {}

    bool IsProcessing() const { return mIsRunning; }  // inlined, name in LastWorld_tools.rso
    int GetLastError() const;        // 0x803B8144, name from LastWorld_tools.rso, inferred from its body
    void ClearSlot(int slot);        // 0x803B8160, name descriptive: overwrites a save slot with zeroes
    // 0x803B8200, name descriptive: marks the transfer as running, allocates +0x150 if asked to
    void StartTransfer(int allocate);
    void EndTransfer();              // 0x803B8270, name descriptive: marks it as finished, frees +0x150

    char mName[0x100];       // +0x48, file name
    bool mIsSave;            // +0x148, set by the GameSaveBackground constructor
    unsigned int mSize;      // +0x14C, bytes to transfer
    char* mWriteBuffer;      // +0x150, 0x13560 bytes allocated by GameSaveLoadBackgroundCommon::StartTransfer
    bool mIsRunning;         // +0x154, true while the transfer is running
};

#endif  // GAMESAVELOADBACKGROUNDCOMMON_H
