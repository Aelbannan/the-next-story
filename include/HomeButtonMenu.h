#pragma once
#ifndef HOMEBUTTONMENU_H
#define HOMEBUTTONMENU_H

#include <revolution/HBM.h>

#include "atn/IRender.h"
#include "atn/Texture.h"

namespace atn {
class Task;
}

// The home button menu of the SDK library, sizeof 0xD4 (0x804405F8). The class name is in the RTTI at 0x8078F288, the
// other names are descriptive. The functions that call the library are free functions in the next file (0x80440B24).
class HomeButtonMenu : public atn::IRender {
public:
    enum State {
        STATE_CLOSED = 0,
        STATE_OPEN = 1,
        STATE_END = 2  // the player has chosen to leave the game
    };

    static void CreateInstance(atn::Task* parent);  // 0x804405F8, name descriptive: creates the instance
    void Update();                               // 0x8044073C, name descriptive: once per frame

    explicit HomeButtonMenu(atn::Task* parent);  // inlined in HomeButtonMenu::CreateInstance
    virtual ~HomeButtonMenu();
    virtual void Render(atn::RenderManager* render);

    // Inlined in ErrorManager::Update, the name is descriptive.
    bool IsOpen() const { return mState == STATE_OPEN; }

    static HomeButtonMenu* instance_;  // 0x8087F4E8

    HBMDataInfo mInfo;               // +0x04
    HBMControllerData mControllers;  // +0x44
    int mState;                      // +0x84
    int mIsEnabled;                  // +0x88, 0: the menu cannot be opened
    int mIsIconVisible;              // +0x8C, 1 while the icon shows that the menu cannot be opened
    int mIsIconEnabled;              // +0x90
    atn::Task* mParent;              // +0x94
    unsigned char* mSoundData;       // +0x98, HomeButtonSe.arc
    unsigned char* mSoundBuffer;     // +0x9C
    atn::Texture mIcon;              // +0xA0
    int mIconTime;                   // +0xD0, frames

private:
    void DrawIcon();  // 0x80440994, name descriptive
};

#endif  // HOMEBUTTONMENU_H
