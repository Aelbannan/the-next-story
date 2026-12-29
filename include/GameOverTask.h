#pragma once
#ifndef GAMEOVERTASK_H
#define GAMEOVERTASK_H

#include "atn/Camera.h"
#include "atn/EfpFile.h"
#include "atn/Task.h"
#include "atn/static_vector.h"

class GameLoadTask;

namespace atn {
class D2A_Task;
class FadeColor;
}  // namespace atn

// sizeof 0x298. Creator 0x80376B68, constructor 0x80376BE8, destructor 0x80376D40, vtable 0x8078A4B8.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GameOverTask : public atn::Task {
public:
    // Values of mMenuKind. Names descriptive.
    enum {
        MENU_KIND_CHECK_POINT = 0, MENU_KIND_RETRY = 1, MENU_KIND_NO_CHECK_POINT = 2, MENU_KIND_NO_LOAD = 3,
        MENU_KIND_TITLE_ONLY = 4, MENU_KIND_REVISIT = 5
    };
    // Values of mItems. Names descriptive, from what the line does.
    enum {
        ITEM_CHECK_POINT = 0,
        ITEM_LOAD = 1,  // opens MenuLoadTask
        ITEM_TITLE = 2,
        ITEM_RETRY = 3,  // the check point with GLOBAL_FLAG_RETRY
        ITEM_LEAVE_DUNGEON = 4
    };
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_LOGO = 0,
        STATE_MENU = 1,
        STATE_LOAD_MENU = 2,  // until MenuLoadTask is closed
        STATE_LOADING = 3,    // the check point
        STATE_LOAD_ERROR = 4
    };
    static GameOverTask* SetTask(atn::Task* parent, int menuKind);  // 0x80376B68, name descriptive

    static GameOverTask* instance_;  // 0x8087F440, name descriptive as in the sister classes

    GameOverTask(atn::Task* parent, int menuKind);
    virtual ~GameOverTask();     // slot 0, 0x80376D40
    virtual bool Query();        // slot 1, 0x80376DD8
    virtual void Execute();  // slot 2, 0x803775DC
    virtual void Draw();         // slot 3, 0x803780F8

    void MakeItems();  // 0x80377298, name descriptive
    void SetState(int state);

    atn::D2A_Task* mLayout;               // +0x48, /data/d2anime/ui_gameover.d2a
    atn::D2A_Task* mCursorLayout;         // +0x4C, /data/d2anime/camp_cursor.d2a
    atn::D2A_Task* mDemoEndLayout;        // +0x50, /data/d2anime/ui_demo_end.d2a
    atn::EfpFile mEffect;                 // +0x54, constructed at 0x80376C24
    unsigned char mUnk60[0x4];            // +0x60, never used
    GameLoadTask* mLoadTask;              // +0x64, 0x80376C28
    int mIsReadingHeaders;                // +0x68, 0x80376C38
    int mMenuKind;                        // +0x6C, 0x80376C3C: which texts the menu has
    int mState;                           // +0x70, 0x80376C40
    int mPreviousState;                   // +0x74, 0x80377844
    int mCursor;                          // +0x78, 0x80376C44: selected line
    atn::static_vector<int, 5> mItems;    // +0x7C, cleared at 0x803772BC, pushed in GameOverTask::MakeItems
    atn::Camera mCamera;                  // +0x94, constructed at 0x80376C4C, destroyed at 0x80376D78
    int mFrame;                           // +0x288, 0x80376C54
    atn::FadeColor* mFade;                // +0x28C, 0x80376C60
    unsigned char mUnk290[0x8];           // +0x290, never used
};

#endif  // GAMEOVERTASK_H
