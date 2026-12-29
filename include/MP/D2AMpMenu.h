#pragma once
#ifndef MP_D2AMPMENU_H
#define MP_D2AMPMENU_H

#include <wchar.h>

#include "atn/D2A_Task.h"
#include "atn/StringUtil.h"
#include "atn/TaskGroup.h"

namespace MP {
class D2AMpMenu;
}

namespace MP {

// Main menu of the online game: title, choice of the match, choice of the rules and the ranking. sizeof 0x29B0
// (0x804AE820), constructor 0x804AE888, vtable 0x80790AB0. The names of this class and of the RANKING_DATA_LIST
// classes are from RTTI; member names are descriptive, method names are descriptive or keep their address.
// The names of the members without another source are descriptive.
class D2AMpMenu : public atn::Task {
public:
    // Values of mNameState. Names descriptive.
    enum { NAME_STATE_NOTICE = 0, NAME_STATE_QUESTION = 1, NAME_STATE_WARNING = 2, NAME_STATE_KEYBOARD = 3 };
    // Values of mMode. Names descriptive; Manager2 has other numbers for them (GameMode).
    enum {
        MODE_NONE = 0,
        MODE_TEAM = 1,
        MODE_RAID = 2,
        MODE_PLAYER = 3  // everyone alone
    };
    static D2AMpMenu* GetInstance() { return instance_; }    // 0x804D16D0, weak
    // 0x804AE820, name descriptive: creates the instance when needed
    static D2AMpMenu* CreateInstance(atn::Task* parent);

    static D2AMpMenu* instance_;  // 0x8087F59C, name descriptive as in the sister classes

    explicit D2AMpMenu(atn::Task* parent);  // 0x804AE888
    virtual ~D2AMpMenu();                   // slot 0, 0x804AF288
    virtual bool Query();                   // slot 1, 0x804AF384
    virtual void Execute();                 // slot 2, 0x804B0F58
    virtual void Draw();                    // slot 3, 0x804B2C20
    virtual void OnOpen();                  // slot 5, 0x804B0A70, name descriptive
    virtual void OnClose();                 // slot 6, 0x804B0A74, name descriptive

    // Values of mState. The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_TITLE = 2,
        STATE_QUIT = 3,          // asks whether to leave the online game
        STATE_SET_MESSAGE = 4,
        STATE_NAME = 5,
        STATE_FRIEND = 6,
        STATE_CONNECT = 7,
        STATE_DISCONNECT = 8,    // asks whether to go back to the title
        STATE_MATCH = 9,
        STATE_GAME = 10,         // raid or versus
        STATE_FRIEND_ROOM = 11,
        STATE_MATCHING = 12,
        STATE_LOBBY = 13,
        STATE_LOAD = 15,
        STATE_PLAY = 16,
        STATE_RANKING_LOAD = 17,
        STATE_RANKING = 18,
        STATE_FADE_OUT = 19,
        STATE_END = 20,
        STATE_21 = 21,
        STATE_CLOSE = 22,
        STATE_NUM = 23
    };

    enum {
        FRIEND_ICON_NUM = 3,
        RANKING_ROW_NUM = 10,
        RANKING_TAB_NUM = 3
    };

    // One line of a ranking, sizeof 0x50.
    struct RANKING_ENTRY {
        RANKING_ENTRY() { Clear(); }   // 0x804AF1BC
        ~RANKING_ENTRY() { Clear(); }  // 0x804AF210
        void Clear() {
            mPlace = 0;
            mScore = 0;
            mPlayer = -1;
            mValid = 0;
            atn::swprintf(mName, L"");
        }

        int mPlace;         // +0x00
        int mScore;         // +0x04
        wchar_t mName[32];  // +0x08
        int mValid;         // +0x48
        int mPlayer;        // +0x4C, compared with the number of the own player (0x804B4064)
    };

    // The vtable follows the two members.
    class RANKING_DATA_LIST {
    public:
        RANKING_DATA_LIST() : mTop(0), mNum(0) {}

        int mTop;  // +0x00, first line on the screen
        int mNum;  // +0x04, number of lines in the ranking

        virtual int getCount() = 0;
        virtual RANKING_ENTRY* getEntry(int index) = 0;

        void Clear() {
            for (int i = 0; i < getCount(); i++) {
                getEntry(i)->Clear();
            }
        }
        // Inlined in MP::D2AMpMenu::UpdateRanking.
        bool IsValid(int index) {
            RANKING_ENTRY* entry = getEntry(index);
            return entry == 0 ? false : entry->mValid != 0;
        }
    };

    class RANKING_DATA_LIST_IMPL_NEAR : public RANKING_DATA_LIST {
    public:
        virtual int getCount() { return 30; }  // 0x804B4C18
        virtual RANKING_ENTRY* getEntry(int index) {  // 0x804B4BB0
            if (index < 0 || index >= getCount()) {
                return 0;
            }
            return &mEntries[index];
        }

    private:
        RANKING_ENTRY mEntries[30];  // +0x0C
    };

    class RANKING_DATA_LIST_IMPL_TOP : public RANKING_DATA_LIST {
    public:
        virtual int getCount() { return 30; }  // 0x804B4BA8
        virtual RANKING_ENTRY* getEntry(int index) {  // 0x804B4B40
            if (index < 0 || index >= getCount()) {
                return 0;
            }
            return &mEntries[index];
        }

    private:
        RANKING_ENTRY mEntries[30];  // +0x0C
    };

    class RANKING_DATA_LIST_IMPL_FRIEND : public RANKING_DATA_LIST {
    public:
        virtual int getCount() { return 65; }  // 0x804B4B38
        virtual RANKING_ENTRY* getEntry(int index) {  // 0x804B4AD0
            if (index < 0 || index >= getCount()) {
                return 0;
            }
            return &mEntries[index];
        }

    private:
        RANKING_ENTRY mEntries[65];  // +0x0C
    };

    // Fade over the whole screen. The names are descriptive.
    class Fade {
    public:
        enum Type {
            NONE = 0,
            BLACK_IN = 1,
            BLACK_OUT = 2,
            WHITE_IN = 3
        };

        Fade() { Clear(); }
        ~Fade() { Clear(); }

        void Clear() {
            mType = 0;
            mLength = 0;
            mTime = 0;
            mFinished = 0;
        }
        void Start(int type, int length) {
            mType = type;
            mLength = length;
            mTime = 0;
            mFinished = 0;
        }
        void Update() {
            if (mType != 0 && !mFinished) {
                mTime++;
                if (mTime >= mLength) {
                    mTime = mLength;
                    mFinished = 1;
                }
            }
        }
        void Draw();
        bool IsActive() const { return mType != 0; }
        bool IsEnd() const { return mTime == mLength; }

    private:
        int mType;      // +0x00
        int mTime;      // +0x04
        int mLength;    // +0x08
        int mFinished;  // +0x0C
        int mUnk10;     // +0x10, never used
    };

    void SetState(int state);      // 0x804AF520, name descriptive: next state
    void ShowProfile();            // inlined in MP::D2AMpMenu::SetState, descriptive name: own name and experience
    void EndPrevState();           // 0x804B0A78, name descriptive: ends the previous state
    void UpdateTitle();            // 0x804B12F8, name descriptive: input of the title
    void UpdateMatch();            // 0x804B1528, name descriptive: input of the choice of the match
    void UpdateRankingWait();      // 0x804B1C88, name descriptive
    void UpdateRanking();          // 0x804B1E48, name descriptive: input of the ranking
    void UpdateGame();             // 0x804B274C, name descriptive: input of the choice of the game
    void UpdateName();             // 0x804B2934, name descriptive: input of the name
    void DrawMatch();              // 0x804B3494, name descriptive: draws the choice of the match
    void DrawRanking();            // 0x804B3838, name descriptive
    void DrawGame();               // 0x804B39F8, name descriptive: draws the choice of the game
    // 0x804B3C78, name descriptive: turns the name of the ranking
    void PlayRankingName(int before, int after, int direction);
    void SetRankingRows(int tab, int top, int num);     // 0x804B3EFC, name descriptive: fills the lines of the ranking
    void SetModeRule(int mode);                         // 0x804B4150, name descriptive: sets the rules of a mode
    const wchar_t* GetHelpText(int state, int cursor);  // 0x804B424C, name descriptive

    void StartFadeIn(int length) { mFade.Start(Fade::BLACK_IN, length); }  // 0x804D60F0, name descriptive
    void StartFadeOut(int length) { mFade.Start(Fade::BLACK_OUT, length); }  // inlined at 0x804D2578
    bool IsFadeEnd() const { return mFade.IsEnd(); }    // inlined in MP::D2AMpMenuResult::Execute
    int GetState() const { return mState; }             // 0x804D6148
    bool IsEnd() const { return mState == STATE_END; }  // 0x804D6150
    int GetMode() const { return mMode; }                 // inlined in D2AMpMenuLobby.cpp
    int GetTab() const { return mTab; }                       // 0x804D6648
    void SetNextCursor(int cursor) { mNextCursor = cursor; }  // 0x804D65D8
    void RequestSkip() { mSkip = 1; }                         // 0x804D6018, name descriptive

private:
    int GetInput(int count);
    void DrawCursor(atn::D2A_Task* task);
    void StartKeyboard();
    void ClearCursors() {
        for (int i = 0; i < STATE_NUM; i++) {
            mCursors[i] = -1;
        }
    }
    void ReadRanking();
    void SetMode(int mode, int gameMode);

    atn::D2A_Task* mTitleBase;                        // +0x48, online_title_top_base.d2a
    atn::D2A_Task* mTitleLogo;                        // +0x4C, online_title_logo.d2a
    atn::D2A_Task* mMatchBase;                        // +0x50, online_match_select_base.d2a
    atn::D2A_Task* mMatchLogo;                        // +0x54, online_match_select_logo.d2a
    atn::D2A_Task* mFriendOn[FRIEND_ICON_NUM];        // +0x58, online_friend_on.d2a
    atn::D2A_Task* mProfile;                          // +0x64, online_profile.d2a
    atn::D2A_Task* mGameBase;                         // +0x68, online_game_select_base.d2a
    atn::D2A_Task* mGameLogo;                         // +0x6C, online_game_select_logo.d2a
    atn::D2A_Task* mInfoBack;                         // +0x70, online_info_back.d2a
    atn::D2A_Task* mInfoCancel;                       // +0x74, online_info_cancel.d2a
    atn::D2A_Task* mSideSelect;                       // +0x78, online_side_select.d2a
    atn::D2A_Task* mLoadRanking;                      // +0x7C, online_load_ranking.d2a
    atn::D2A_Task* mRankingBase;                      // +0x80, online_ranking_base.d2a
    atn::D2A_Task* mRankingLogo;                      // +0x84, online_ranking_logo.d2a
    atn::D2A_Task* mRankingSelect;                    // +0x88, online_ranking_select.d2a
    atn::D2A_Task* mRankingList[RANKING_ROW_NUM];     // +0x8C, online_ranking_list.d2a
    atn::D2A_Task* mScrollBar;                        // +0xB4, scroll_bar.d2a
    atn::D2A_Task* mConnect;                          // +0xB8, online_connect_base.d2a
    int mState;                                       // +0xBC
    int mPrevState;                                   // +0xC0

public:
    int mMode;                                        // +0xC4, MODE_

private:
    int mTab;                                         // +0xC8, which ranking
    int mOwnRow;                                      // +0xCC, line of the own player, -1 for none
    int mReady;                                       // +0xD0, Query has finished
    int mHasFriend;                                   // +0xD4
    int mSkip;                                        // +0xD8, skips one Execute
    int mCanShow;                                     // +0xDC, ranking requested or shown; STATE_CONNECT: not locked
    int mIsFirstRequest;                              // +0xE0, second argument of RequestRanking
    int mCursor;                                      // +0xE4
    int mNextCursor;                                  // +0xE8, cursor of the next title, -1 for none
    int mArrowTimes[2];                               // +0xEC, flashing of the arrows of the ranking, -1 for none
    int mCursors[STATE_NUM];                          // +0xF4, last cursor of every state, -1 for none
    int mCancelTime;                                  // +0x150
    int mNameState;                                   // +0x154, NAME_STATE_
    atn::D2A_TaskGroup<atn::D2A_Task*, 64> mLayouts;  // +0x158
    RANKING_DATA_LIST* mRankings[RANKING_TAB_NUM];    // +0x25C
    RANKING_DATA_LIST_IMPL_NEAR mNearList;            // +0x268
    RANKING_DATA_LIST_IMPL_TOP mTopList;              // +0xBD4
    RANKING_DATA_LIST_IMPL_FRIEND mFriendList;        // +0x1540
    Fade mFade;                                       // +0x299C
};

}  // namespace MP

#endif  // MP_D2AMPMENU_H
