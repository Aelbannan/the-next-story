#pragma once
#ifndef GAMESAVELOADCOMMON_H
#define GAMESAVELOADCOMMON_H

#include <revolution/os/OSTime.h>
#include <string.h>

#include "GameSaveData.h"
#include "atn/Task.h"

// Header of one save slot, sizeof 0xB8. Constructor 0x803BE8B4. The name is from LastWorld_tools.rso.
// The names of the members are descriptive, unless a comment says something else.
class GameSaveDataHeader {
public:
    enum { VERSION = 15, MEMBER_MAX = 7 };

    // The members of the party. The names of the types and of the functions
    // with a real name are from LastWorld_tools.rso.
    struct Member {
        int mCharaId;  // +0x00
        int mLevel;    // +0x04
    };
    struct MemberList {
        void Clear() { memset(mMembers, 0, sizeof(mMembers)); }

        Member mMembers[MEMBER_MAX];  // +0x00
    };

    GameSaveDataHeader();

    void Create(const GameSaveData& data, const OSCalendarTime& time);  // 0x803BE8C0
    void SetMembers(GameSaveDataHeader& other);                         // 0x803BEA08
    void SetVersion(int version) { mVersion = version; }  // inlined, name in LastWorld_tools.rso
    // 0x803BEA7C, name descriptive: sets the checksum
    void SetCrc();
    int IsEnable() const;                                               // 0x803BEAB4
    int IsBroken() const;  // 0x803BEB54, name descriptive: is the checksum wrong; 0 before version 13

    int mIsValid;                // +0x00, cleared by the constructor
    int mVersion;                // +0x04
    OSCalendarTime mTime;        // +0x08
    GameSceneSaveData::MapInfo mMapInfo;  // +0x30
    MemberList mMembers;         // +0x38
    int mPlayTime;                  // +0x70, GameTask::mPlayTime: time played in frames, 30 a second (0x8011A29C)
    int mChapterNo;              // +0x74, the act is this / 100000 (0x80119FD4)
    int mIsClear;                // +0x78, GLOBAL_FLAG_SECOND_PLAYTHROUGH
    int mStoryLogNo;             // +0x7C, GLOBAL_FLAG_STORY_LOG
    int mIsDemo;                 // +0x80, Config::mIsDemo was set
    unsigned char mUnk84[0x30];  // +0x84, never used
    unsigned int mCrc;           // +0xB4, checksum of everything before it
};

// Base of GameLoadTask and GameSaveTask, own members end at 0xD68. Constructor 0x803B82C0, vtable 0x8078B588.
// The class name is from RTTI.
// The names of the members are descriptive, unless a comment says something else.
class GameSaveLoadCommon : public atn::Task {
public:
    // Values of mReadState. Names descriptive, from what each value does.
    enum {
        READ_NONE = 0, READ_OPEN = 1, READ_OPENING = 2, READ_START = 3, READ_READING = 4, READ_CLOSE = 5,
        READ_CLOSING = 6, READ_ERROR = 7
    };
    explicit GameSaveLoadCommon(atn::Task* parent);
    virtual ~GameSaveLoadCommon();

    // 0x803B83A4: path of the save file and the offset of a slot in it. The name is from LastWorld_tools.rso.
    static void GetSaveFilename(char* name, int& offset, int slot);
    // removed by the linker, the name is from LastWorld_tools.rso
    static void GetSaveFilenameOld(char* name, int slot);
    // 0x803B8454, name descriptive: the same for the data of the system
    static void GetSystemFileName(char* name, int& offset);
    // The next two names are from LastWorld_tools.rso.
    static void GetSaveBannerFilename(char* name);             // 0x803B84DC
    static void GetWholeSaveFilename(char* name, int& size);  // 0x803B854C: path (may be 0) and size of the save file
    static int ExistsFile(const char* name);  // 0x803B8AC4, name descriptive: is there a file with the path
    // 0x803B85EC, name in LastWorld_tools.rso, likely this one: reads all slot headers synchronously
    void ReadSaveDataList();
    // 0x803B8758, name descriptive: starts to read the header of a slot, or of all with -1
    void StartReadHeaders(int slot);
    int UpdateReadHeaders();     // 0x803B87A8, name descriptive: reads the headers, 0 when it is finished
    void DrawSlotList(const GameSaveDataHeader* headers);  // 0x803B8B08, name descriptive

    int mCursor;                     // +0x48, cleared by the constructor
    // Inlined in CampSaveLoad.cpp; the name is descriptive.
    const GameSaveDataHeader& GetHeader(int slot) const { return mHeaders[slot]; }

    GameSaveDataHeader mHeaders[17];  // +0x4C, constructed at 0x803B8300
    int mReadState;                   // +0xC84, cleared by the constructor
    int mReadSlot;                    // +0xC88, cleared by the constructor
    int mLastSlot;                    // +0xC8C, cleared by the constructor
    unsigned char mUnkC90[0x10];      // +0xC90, never used
    char mHeaderBuffer[0xC0];         // +0xCA0, buffer for one header, cleared at 0x803B87F4
    int mHasHeaders;                  // +0xD60, cleared by the constructor
    int mShowList;                    // +0xD64, 1: the task shows the slots itself; 0 if a menu does it
};

#endif  // GAMESAVELOADCOMMON_H
