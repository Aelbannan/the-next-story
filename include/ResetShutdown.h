#pragma once
#ifndef RESETSHUTDOWN_H
#define RESETSHUTDOWN_H

namespace atn {
class FadeColor;
}

// Restarts the game, returns to the Wii Menu or turns the console off, sizeof 0x30 (0x80570C54). The class name is in
// the boost::bind type at 0x807561F4 (0x8047A4C8 binds 0x80570CFC to the instance),
// the names of the methods are descriptive.
// The names of the members are descriptive, unless a comment says something else.
class ResetShutdown {
public:
    // 0x80570C54, name descriptive: creates instance_, sets the callbacks of the reset and the power button
    static void CreateInstance();
    ResetShutdown();            // inlined in ResetShutdown::CreateInstance
    void Update();              // 0x80570CFC, name descriptive: once per frame and while the game waits
    // The three ask for one of the ends; with an argument it comes at once, without the fade.
    void RequestRestart(int isImmediate);  // 0x805714E0, name descriptive: OSRestart
    void RequestReturnToMenu(int isImmediate);  // 0x80571560, name descriptive: OSReturnToMenu
    void RequestReturnToDataManager(int isImmediate);  // 0x805715C8, name descriptive: OSReturnToDataManager
    // The same for OSShutdownSystem, inlined in OnPowerButton and ResetShutdown::Update. The name is descriptive.
    void RequestShutdown();

    static ResetShutdown* instance_;  // 0x8087F9A0

    int mRestartRequest;      // +0x00, 1: OSRestart
    int mShutdownRequest;     // +0x04, 1: OSShutdownSystem (0x80570BD4)
    int mIsImmediate;         // +0x08, argument of the three functions
    int mMenuRequest;         // +0x0C, 1: OSReturnToMenu
    int mDataManagerRequest;  // +0x10, 1: OSReturnToDataManager
    int mIsBlackOut;          // +0x14, 1: the home button menu fades out
                              // (HBMStartBlackOut) and is still needed for the end
    atn::FadeColor* mFade;    // +0x18, fade before the end
    int mIdleFrame;           // +0x1C, frames without input
    int mNoFade;              // +0x20, 1: end without a fade
    int mIsSaving;            // +0x24, 1 while the save file is written; the two buttons have to wait
    int mRestartPending;      // +0x28, 1: the reset button was pressed during that time
    int mShutdownPending;     // +0x2C, 1: the same for the power button

private:
    // Inlined, the names are descriptive.
    void StopGame();   // no error messages, no sequence and no home button menu any more
    void StartFade();  // or the end at once if there can be no fade
};

#endif  // RESETSHUTDOWN_H
