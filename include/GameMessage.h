#pragma once
#ifndef GAMEMESSAGE_H
#define GAMEMESSAGE_H

#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/static_string.h"
#include "std/basic_string.h"

// Text of a message table, sizeof 0x38. The name is in LastWorld_tools.rso (argument of GameTextMessageWindow::Open).
// The names of the members are descriptive, unless a comment says something else.
struct GameMessage {
    GameMessage() : mId(0), mUnk04(0), mText(0), mCharaId(0), mWaitFrame(0), mTime(0) {}
    ~GameMessage() {}  // 0x80366364

    int mId;                                  // +0x00: number of the text
    int mUnk04;                               // +0x04, never read
    wchar_t* mText;                           // +0x08 (0x802C2B40)
    int mCharaId;                             // +0x0C, speaker
    atn::static_string<32, char> mVoiceName;  // +0x10
    int mWaitFrame;                           // +0x30, frames before the message is shown
    int mTime;                                // +0x34, frames that it stays, 0 for the length of the voice
};

// Texts of a sequence, of a scene (GameScene +0x11C) and of the game (GameTask +0x54F4, preload/game_start_dg.pk).
// sizeof 0x18, constructor 0x8053E4B0, destructor 0x803663A4, loaded by 0x803B3C10.
// The names of the members are descriptive, unless a comment says something else.
class GameMessageList {
public:
    void Parse(const wchar_t* data, unsigned int size);        // 0x803B35FC, name descriptive: reads the messages
    void Destroy();                                            // releases the messages and the file
    const GameMessage* GetMessage(int id) const;               // 0x803B3B38: text with the number, or 0
    void LoadRequest(const char* name);                        // requests the file
    bool IsLoading();                                          // is it loading; reads the messages at the end

    atn::SimpleArray<wchar_t> mTexts;         // +0x00, freed with delete[] without destructors;
                                              // the element type is inferred
    atn::SimpleArray<GameMessage> mMessages;  // +0x08
    atn::LH_Binary mFile;                     // +0x10
};

// Puts values into a text: $V[n] number, $I[n] name of an item, $T[n] content of a treasure box. An L or a G before n
// takes n from a local or a global flag. Always returns true.
bool ReplaceTextValues(std::wstring& text);  // 0x803B3D2C, name descriptive

#endif  // GAMEMESSAGE_H
