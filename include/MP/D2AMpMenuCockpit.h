#pragma once
#ifndef MP_D2AMPMENUCOCKPIT_H
#define MP_D2AMPMENUCOCKPIT_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"

namespace MP {
class D2AMpMenuCockpit;
}

namespace MP {

// Display of an online match: start signal, time and points, crowns, names of the team and notices. sizeof 0x110
// (0x804B4C50). The class name is from RTTI; member names are descriptive, method names are descriptive or keep their
// address.
class D2AMpMenuCockpit : public atn::Task {
public:
    static D2AMpMenuCockpit* GetInstance() { return instance_; }  // 0x804D16D8, weak
    // 0x804B4C50, name descriptive: creates the instance when needed
    static D2AMpMenuCockpit* CreateInstance(atn::Task* parent);

    static D2AMpMenuCockpit* instance_;  // 0x8087F5A8, name descriptive as in the sister classes

    explicit D2AMpMenuCockpit(atn::Task* parent);  // 0x804B4CB8
    virtual ~D2AMpMenuCockpit();                   // slot 0, 0x804B4F70
    virtual bool Query();                          // slot 1, 0x804B4FE0
    virtual void Execute();                        // slot 2, 0x804B5320
    virtual void Draw();                           // slot 3, 0x804B5494
    virtual void OnOpen();                         // slot 5, 0x804B6984, name descriptive
    virtual void OnClose();                        // slot 6, 0x804B531C, name descriptive

    // Values of mState. The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_START = 1,  // the start signal is shown
        STATE_PLAY = 2,
        STATE_CLOSE = 3,
        STATE_END = 4
    };

    void SetState(int state);  // 0x804B50C0, name descriptive: next state
    // 0x804B5360, name descriptive: waits for the end of the start signal and plays its voices
    void UpdateStart();
    void UpdateNames();        // 0x804B5B10, name descriptive: places the crowns and the names over the characters
    void SetTime(int time);    // 0x804B6204, name descriptive: shows the time in seconds, a negative one hides it
    void SetTeamScore(int score, int side);  // 0x804B671C, name descriptive: shows the points of a team
    void ShowNotice(int no);   // 0x804B67E4, name descriptive: shows a NOTICE_ of Manager2.h
    void SkipNotices();        // 0x804B691C, name descriptive: skips the notices to their end
    void End();                // 0x804B6944, name descriptive: hides everything

private:
    enum {
        PLAYER_NUM = 8
    };

    void PlacePoints();

    atn::D2A_Task* mReadyGo;                          // +0x48, arena_ready_go_xx.d2a
    atn::D2A_Task* mPoint;                            // +0x4C, online_point.d2a, time and points
    atn::D2A_Task* mCrown[PLAYER_NUM];                // +0x50, icon_crown.d2a
    atn::D2A_Task* mName[PLAYER_NUM];                 // +0x70, ui_player_name.d2a
    atn::D2A_Task* mHealer;                           // +0x90, ui_healer_att.d2a
    atn::D2A_Task* mMagician;                         // +0x94, ui_magician_att.d2a
    atn::D2A_Task* mPopup;                            // +0x98, ui_mp_info_popup.d2a
    int mState;                                       // +0x9C
    int mPrevState;                                   // +0xA0
    int mUnkA4;                                       // +0xA4, only cleared
    atn::D2A_TaskGroup<atn::D2A_Task*, 24> mLayouts;  // +0xA8
    int mVoiceNo;                                     // +0x10C, number of voices of the start signal that were played
};

}  // namespace MP

#endif  // MP_D2AMPMENUCOCKPIT_H
