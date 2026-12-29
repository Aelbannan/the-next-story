#pragma once
#ifndef GAMESYSTEMSAVEDATA_H
#define GAMESYSTEMSAVEDATA_H

// First 0x20 bytes of the save file. The class name is in LastWorld_tools.rso, whose debug symbols have it at the
// place of GameSaveBackground::mSystemSaveData.
// The names of the members are descriptive, unless a comment says something else.
struct GameSystemSaveData {
    // Bit of mFlags. The name is descriptive.
    enum {
        FLAG_TUTORIAL_SHOWN = 1  // Config::mSaveTutorialShown
    };
    GameSystemSaveData();  // 0x803CE3B8
    void Save();           // 0x803CE408, name descriptive: copies the values of GameTask and Config
    // 0x803CE448, empty in the game. Changes between the byte order of the file and that of the host. Called after Save and before the loaded data is used, exactly as GameSaveData::Swap, so the name
    // is taken from there; not proven.
    void Swap();
    int IsBroken();        // 0x803CE44C, name descriptive: 1 if a value is not valid

    int mChapterNo;              // +0x00, GameTask +0x10D0, valid from 0 to 999999
    int mUnk04;                  // +0x04, always 0, valid from 0 to 999
    short mSaveSlot;             // +0x08, Config::mSaveSlot, valid from 0 to 16
    unsigned short mFlags;       // +0x0A, bit 0 is set with Config +0x1140
    unsigned char mUnk0C[0x14];  // +0x0C, cleared by the constructor, never read
};

#endif  // GAMESYSTEMSAVEDATA_H
