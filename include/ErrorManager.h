#pragma once
#ifndef ERRORMANAGER_H
#define ERRORMANAGER_H

#include <boost/scoped_ptr.hpp>
#include <revolution/os/OSFont.h>

namespace atn {
class D2A_Task;
class FadeColor;
}  // namespace atn

// Shows the messages for errors of the disc drive, of the Wii Remote and of the save data, and pauses the game while
// one is visible. sizeof 0x4C (0x80363CE4). The class name is in the boost::bind types at 0x807561AC (0x8047A4C8 binds
// 0x80363DBC and 0x803646C4 to the instance), the names of the methods are
// descriptive.
// The names of the members are descriptive, unless a comment says something else.
class ErrorManager {
public:
    // Bits of mPauseFlags, what is paused. Names descriptive.
    enum { PAUSE_GAME = 1, PAUSE_SOUNDS = 2, PAUSE_REVERB = 4, PAUSE_MOVIE = 8 };
    // Numbers of the messages in the table. 1 to 6 are found by Update, the others are shown with ShowSaveError. The
    // names are descriptive.
    enum Error {
        ERROR_NONE = 0,
        ERROR_DVD_FATAL = 1,
        ERROR_DVD_NO_DISK = 2,
        ERROR_DVD_WRONG_DISK = 3,
        ERROR_DVD_RETRY = 4,
        ERROR_PAD_DISCONNECTED = 5,
        ERROR_PAD_NO_EXTENSION = 6,
        ERROR_NAND_BROKEN = 12,  // with a choice
        ERROR_NAND_BROKEN2 = 21,  // the same text
        ERROR_OPEN_DATA_MANAGER = 30,  // with a choice
        ERROR_NUM = 31
    };

    static void CreateInstance();  // 0x80363CE4, name descriptive: creates instance_
    ErrorManager();             // 0x80363D38
    void Update();              // 0x80363DBC, name descriptive: once per frame, looks for errors
    void Draw();                // 0x803646C4, name descriptive: draws the message if the layouts cannot be used
    void LoadSystemFont();      // 0x80364BE8, name descriptive: loads the font of the console and prepares GX for it
    void DrawChar(int x, int y, int u, int v);  // 0x80364DB4, name descriptive: draws one character
    void ShowSaveError(int error);  // 0x80364E7C, name descriptive: opens a message about the save data
    void UpdateCursor();          // 0x8036503C, name descriptive: moves the cursor of a message with a choice
    void CloseMessage();          // 0x80365320, name descriptive: closes the message

    // The game has both only inlined in ErrorManager::Draw, the names are descriptive. They set up GX for a texture of
    // the font of the console and draw a line of text with it.
    // The type of the texture is that of OSGetFontTexture and GXInitTexObj.
    void LoadFontTexture(void* texture);
    void DrawString(int x, int y, const char* message);

    static ErrorManager* GetInstance() { return instance_; }  // 0x804D16F4
    int GetError() const { return mError; }                   // inlined in ErrorManager::Update
    int GetChoice() const { return mChoice; }                 // 0x804D6038

    // Inlined in ErrorManager::Update and Draw: the layouts cannot be used, the font of the console is needed.
    bool IsLoading() const { return mIsLoading || mIsLayoutLocked || !mIsLayoutReady; }

    // Inlined in the constructor of the GameScene and in NewTitleTask, the name is descriptive.
    void SetLoading(int loading) {
        mIsLoading = loading;
        mIsLayoutLocked = loading;
    }

    static ErrorManager* instance_;  // 0x8087F420

    int mError;                       // +0x00, Error that is shown
    int mLastError;                   // +0x04, the one before
    int mWaitFrame;                   // +0x08, frames until the message may disappear
    int mCheckPad;                    // +0x0C, 1 while the Wii Remote is checked
    int mExtensionWaitFrame;          // +0x10, frames until the extension is checked after a new connection
    unsigned int mPauseFlags;         // +0x14, PAUSE_, what is paused
    int mIsLoading;                   // +0x18, 1 while files are loaded
    int mIsLayoutLocked;              // +0x1C, the same, and the layouts are not made yet
    int mIsStopped;                 // +0x20, 1 turns Update off
    atn::D2A_Task* mErrorLayout;      // +0x24, layout for the errors that are found
    atn::D2A_Task* mSaveErrorLayout;  // +0x28, layout for a message of ShowSaveError
    atn::D2A_Task* mChoiceLayout;     // +0x2C, layout with a choice
    atn::D2A_Task* mCursorLayout;     // +0x30
    int mIsLayoutReady;               // +0x34, 1 when the layouts are ready
    int mIsErrorClosing;              // +0x38, 1 while mErrorLayout disappears
    int mIsSaveErrorClosing;          // +0x3C, 1 while mSaveErrorLayout or mChoiceLayout disappears
    int mChoice;                      // +0x40, choice, 0 is yes
    atn::FadeColor* mFade;            // +0x44, black screen
    boost::scoped_ptr<OSFontHeader> mFont;  // +0x48, font of the console
};

#endif  // ERRORMANAGER_H
