#pragma once
#ifndef GAMELOADTASK_H
#define GAMELOADTASK_H

#include "GameSaveLoadCommon.h"
#include "atn/static_string.h"

class GameLoadBackground;

// sizeof 0x14F80. Creator 0x803B27F8, constructor 0x803B2870, destructor 0x803B29E8, vtable 0x8078B3A0.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GameLoadTask : public GameSaveLoadCommon {
public:
    // Values of mState. Names descriptive, from what each value does. 2 is not used.
    enum { STATE_INIT = 0, STATE_SELECT = 1, STATE_LOADING = 3, STATE_CLOSE = 4, STATE_DELETING = 5 };
    // sizeof 0x44, copied word by word to +0xD6C. The name is from LastWorld_tools.rso.
    struct Option {
        Option(const char* sequence, int mode) : mSequence(sequence), mMode(mode) {}  // 0x80572E70

        atn::static_string<64, char> mSequence;  // +0x00, if it is empty +0x40 decides (0x803B295C)
        int mMode;                               // +0x40
    };

    static GameSaveDataHeader backupHeader_;  // 0x807C8508, header of the save data that was loaded
    static int saveDataIndex_;                // 0x8087DD60, slot of the save data for the next GameTask
    static int saveDataVersion_;              // 0x8087DD64, and its version

    // Inlined; the names are in LastWorld_tools.rso.
    static GameSaveData* GetSaveData() { return saveData_; }
    static GameSaveDataHeader& GetBackupHeader() { return backupHeader_; }
    static int GetSaveDataIndex() { return saveDataIndex_; }
    static int GetSaveDataVersion() { return saveDataVersion_; }

    static GameLoadTask* SetTask(atn::Task* parent, const Option& option);  // 0x803B27F8

    GameLoadTask(atn::Task* parent, const Option& option);
    virtual ~GameLoadTask();     // slot 0, 0x803B29E8
    virtual bool Query();        // slot 1, 0x803B2A40
    virtual void Execute();  // slot 2, 0x803B2A68
    virtual void Draw();         // slot 3, 0x803B30D8

    // 0x803B2FBC, name descriptive: makes the GameSaveData from the file that has been read
    void MakeSaveData(int slot);
    void StartLoad(int slot);    // 0x803B3270, name descriptive: reads the file of a slot
    void DeleteSlot(int slot);   // 0x803B3310, name descriptive: deletes a slot

    static GameSaveData* saveData_;  // 0x8087F460, save data for the next GameTask; the name is in LastWorld_tools.rso

    int mState;                           // +0xD68, 0x803B28E8
    Option mOption;                       // +0xD6C, copied from the constructor argument
    bool mUseTestHeaders;                 // +0xDB0, 0x803B2930
    bool mUnkDB1;                         // +0xDB1, 0x803B2934, only set by the constructor
    unsigned char mUnkDB2[0x2];           // +0xDB2, never used
    GameSaveDataHeader mTestHeaders[17];  // +0xDB4, constructed at 0x803B293C
    unsigned char mUnk19EC[0x14];         // +0x19EC, never used
    signed char mBuffer[0x13560];         // +0x1A00, save file: a GameSaveDataHeader and 0x134A8 bytes of GameSaveData
                                          // (0x803B2DFC)
    GameLoadBackground* mBackground;      // +0x14F60, 0x803B2958
    unsigned char mUnk14F64[0x1C];        // +0x14F64, never used
};

#endif  // GAMELOADTASK_H
