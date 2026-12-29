#pragma once
#ifndef MP_D2AMPMENULOBBY_H
#define MP_D2AMPMENULOBBY_H

#include "MP/Manager2.h"
#include "atn/D2A_Task.h"
#include "atn/FadeColor.h"
#include "atn/TaskGroup.h"
#include "std/vector.h"

namespace MP {
class D2AMpMenuLobby;
}

namespace MP {

// Online lobby: the six players, their characters and the choice of the map, sizeof 0xF98. The class name is from RTTI.
// Member names are descriptive; method names are descriptive or keep their address.
// The names of the members without another source are descriptive.
class D2AMpMenuLobby : public atn::Task {
public:
    // Values of mState, mPrevState and mNextState. Names descriptive.
    enum {
        STATE_NONE = 0,
        STATE_OPEN = 1,
        STATE_QUIT = 2,         // asks whether to leave
        STATE_CHANGE_MODE = 3,  // asks whether to change the mode
        STATE_SELECT = 4,       // character and map
        STATE_SET_RULE = 5,
        STATE_READY = 6,
        STATE_CHOOSE_MAP = 7,   // the cursor runs over the voted maps
        STATE_CLOSE = 8,
        STATE_END = 9,
        STATE_START_GAME = 10   // connects the players for the match
    };
    static D2AMpMenuLobby* GetInstance() { return instance_; }  // 0x804D5FC4, weak
    static D2AMpMenuLobby* CreateInstance(atn::Task* parent, int clearChara, int mode);  // 0x804BBBA0, name descriptive

    static D2AMpMenuLobby* instance_;  // 0x8087F5C4, name descriptive as in the sister classes

    D2AMpMenuLobby(atn::Task* parent, int clearChara, int mode);
    virtual ~D2AMpMenuLobby();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void OnOpen();  // name descriptive
    virtual void OnClose();  // name descriptive

    void SetState(int state);  // 0x804BC628, name descriptive
    void EndPrevState();  // 0x804BD9B8, name descriptive
    int GetInput(int count);  // 0x804BE330, name descriptive
    void UpdateModeQuestion();  // 0x804BE4A4, name descriptive
    void UpdateSelect();  // 0x804BE610, name descriptive
    void UpdateReady();  // 0x804BEDB8, name descriptive
    void UpdateButtonColors();  // 0x804BF550, name descriptive
    void UpdateArrows();  // 0x804BF9AC, name descriptive
    void PlaceSlots();   // 0x804BFB54, name descriptive
    void FollowHostMode();  // 0x804C0094, name descriptive
    void UpdateClose();  // 0x804C0430, name descriptive
    void UpdateTeamSelect();  // 0x804C0548, name descriptive
    void ShowLayouts();  // 0x804C0A40, name descriptive
    void DrawSelect();   // 0x804C0EA4, name descriptive
    void DrawReady();    // 0x804C0F88, name descriptive
    void DrawMapSelect();  // 0x804C1370, name descriptive
    void DrawBalloons();  // 0x804C1634, name descriptive
    void UpdateSlots();  // 0x804C18A8, name descriptive
    void SetMapTime(int time);  // 0x804C2260, name descriptive
    void SetRaidTime(int seconds);  // 0x804C2268, name descriptive
    void ChooseVotedMap();  // 0x804C23E4, name descriptive
    void UpdateMapRoulette(int count);  // 0x804C28A0, name descriptive
    void ShowMapPicture(int map);  // 0x804C2994, name descriptive
    int IsMatchStarting();  // 0x804C2C14, name descriptive: the host has announced the start
    void SkipExecute() { mSkipExecute = 1; }  // inlined in MP::D2AMpMenuMessageList::Execute, the name is descriptive
    // 0x804C2D5C, name descriptive
    void OpenBalloon(const PlayerInfo* player, const wchar_t* text, int time, int type);
    void End();  // 0x804C2F98, name descriptive
    int IsStartDecided();  // 0x804C2F9C, name descriptive

    bool IsClosing() const { return mState == STATE_CLOSE; }  // 0x804D62E8, name descriptive
    void SetMapDecided(int mapDecided) { mMapDecided = mapDecided; }  // 0x804D62FC
    bool IsMapDecided() const { return mMapDecided != 0; }  // inlined in 0x804B0F58, the name is descriptive
    int GetState() const { return mState; }           // 0x804D6358
    atn::FadeColor* GetFade() const { return mFade; }  // 0x804D6378

    void SetRuleState(int state) { mRuleState = state; }  // inlined in Manager2.cpp, name descriptive

private:
    enum {
        SLOT_COUNT = 6,
        MAP_COUNT = 16,
        ARROW_COUNT = 4
    };

    // What the lobby shows of one player, sizeof 0x22C.
    struct Slot {
        Slot() { Clear(); }    // 0x804BC30C
        ~Slot() { Clear(); }   // 0x804BC330
        void Clear() {
            mEmpty = 1;
            mTeam = 0;
            mTextTime = 0;
            mScrollTime = 0;
            mTextType = 0;
            mText[0] = 0;
        }
        // Moves the layouts to the place of the slot.
        void SetPosition(const atn::D2ARect& position) {
            atn::D2ARect rect = position;
            if (mEmpty) {
                mWait->SetVRect("pos0111(1)", rect);
            } else {
                mProfile->SetVRect("pos0001(1)(1)", rect);
                rect = mProfile->GetRect("rank_null");
                mFace->SetVRect("pos0026(1)", rect);
                rect = mProfile->GetRect("fukidasi_null");
                mBalloon->SetVRect("basePos", rect);
                mBalloon2->SetVRect("basePos", rect);
                rect = position;
                mReady->SetVRect("pos0001(1)(1)", rect);
            }
        }

        atn::D2A_Task* mProfile;   // +0x00, online_match_profile.d2a
        atn::D2A_Task* mFace;      // +0x04, online_face_mark.d2a
        atn::D2A_Task* mWait;      // +0x08, online_match_wait.d2a
        atn::D2A_Task* mBalloon;   // +0x0C, online_fukidasi.d2a
        atn::D2A_Task* mBalloon2;  // +0x10, online_fukidasi2.d2a
        atn::D2A_Task* mReady;     // +0x14, online_player_ok.d2a
        int mEmpty;                // +0x18
        int mTeam;                 // +0x1C
        int mTextTime;             // +0x20, frames until the balloon closes
        int mScrollTime;           // +0x24
        int mTextType;             // +0x28, 0 for mBalloon, otherwise mBalloon2
        wchar_t mText[256];        // +0x2C
    };

    void ShowTeamNotice();
    void FollowStart();
    bool StartGame();
    void ShowRule();
    void ShowModeButton(int mode);

    atn::D2A_Task* mUnk48;                            // +0x48, never used
    atn::D2A_Task* mRaidBase;                         // +0x4C, online_raid_base.d2a
    atn::D2A_Task* mRaidTime;                         // +0x50, online_raid_time.d2a
    atn::D2A_Task* mRaidLogo;                         // +0x54, online_raid_logo.d2a
    atn::D2A_Task* mVersusLogo;                       // +0x58, online_versus_logo.d2a
    atn::D2A_Task* mFaceSelect;                       // +0x5C, online_face_select.d2a
    atn::D2A_Task* mUnk60;                            // +0x60, never used
    atn::D2A_Task* mInfoStart;                        // +0x64, online_info_start.d2a
    atn::D2A_Task* mConnect;                          // +0x68, online_connect_base.d2a
    atn::D2A_Task* mMapLogo;                          // +0x6C, online_map_logo.d2a
    atn::D2A_Task* mMapBase;                          // +0x70, online_map_base.d2a
    atn::D2A_Task* mMapList9;                         // +0x74, online_map_list9_base.d2a
    atn::D2A_Task* mMapList5;                         // +0x78, online_map_list5_base.d2a
    atn::FadeColor* mFade;                            // +0x7C
    Slot mSlots[SLOT_COUNT];                          // +0x80
    int mState;                                       // +0xD88
    int mPrevState;                                   // +0xD8C
    int mNextState;                                   // +0xD90
    int mUnkD94;                                      // +0xD94, never used
    int mSkipExecute;                                 // +0xD98, skips one Execute
    int mUnkD9C;                                      // +0xD9C, only set by the constructor
    int mQueryDone;                                   // +0xDA0, never read
    int mMapDecided;                                  // +0xDA4
    int mNoVotes;                                     // +0xDA8, nobody wants a map; never read
    int mNoticeShown;                                 // +0xDAC, ShowTeamNotice took the place of mInfoStart
    int mWaitTime;                                    // +0xDB0
    int mMapCursor;                                   // +0xDB4
    int mConnectTime;                                 // +0xDB8
    int mArrowTimes[ARROW_COUNT];                     // +0xDBC, flashing of the four arrows, -1 for none
    int mMapTime;                                     // +0xDCC
    int mHelpTime;                                    // +0xDD0
    int mMaps[MAP_COUNT];                             // +0xDD4, -1 for none
    int mMapVoted[MAP_COUNT];                         // +0xE14
    int mMapTimeEnd;                                  // +0xE54
    int mMapPicture;                                  // +0xE58
    int mMapVote;                                     // +0xE5C, choice of the local player, the last one is any map
    int mMySlot;                                      // +0xE60
    int mTeamRequest;                                 // +0xE64, number of the request to change the team, -1 for none
    int mCharaRequest;                                // +0xE68, character asked for, -1 for none
    int mChara;                                       // +0xE6C
    int mFirstChara;                                  // +0xE70, first value of mChara, never read
    int mMode;                                        // +0xE74, copy of Manager2::mGameMode
    int mLastTime;                                    // +0xE78, last value of Manager2::mLobbyTimer
    int mTimer;                                       // +0xE7C, frames since the lobby opened
    atn::D2A_TaskGroup<atn::D2A_Task*, 64> mLayouts;  // +0xE80
    std::vector<int> mUnkF84;                         // +0xF84, never filled, never used
    int mRuleState;                                   // +0xF90, never read: 1 the host sets the rule, 2 it has arrived
    int mUnkF94;                                      // +0xF94, never used
};

}  // namespace MP

#endif  // MP_D2AMPMENULOBBY_H
