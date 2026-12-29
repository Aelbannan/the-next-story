#pragma once
#ifndef MP_D2AMPMENURESULT_H
#define MP_D2AMPMENURESULT_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"

namespace MP {
class D2AMpMenuResult;
}

namespace MP {

// Result of a match. sizeof 0x1A8. Creator 0x804C566C, constructor 0x804C56D4, destructor 0x804C5CE8, vtable
// 0x80790EB0. The class name is from RTTI; member names are descriptive, method names are descriptive or keep their
// address.
class D2AMpMenuResult : public atn::Task {
public:
    static D2AMpMenuResult* GetInstance() { return instance_; }  // 0x804D5FD4, weak
    enum State {
        STATE_NONE = 0,
        STATE_TIMEUP = 1,        // "time up", only a pause in some matches
        STATE_ARENA = 2,         // won, lost, draw
        STATE_3 = 3,             // drawn like STATE_ARENA, never set
        STATE_RAID = 4,          // result of a raid
        STATE_RANK_TEAM = 5,     // ranking of a team match
        STATE_RANK_PLAYER = 6,   // ranking of a match of all against all
        STATE_ITEM = 7,          // ranking with the items
        STATE_RANKUP = 8,        // new title
        STATE_CONNECT = 9,       // waits for the others
        STATE_CONNECT_END = 10,  // the last picture of it
        STATE_FADE = 11,
        STATE_END = 12
    };

    // 0x804C566C, name descriptive: creates the instance when needed
    static D2AMpMenuResult* CreateInstance(atn::Task* parent);

    static D2AMpMenuResult* instance_;  // 0x8087F5E4, name descriptive as in the sister classes

    explicit D2AMpMenuResult(atn::Task* parent);
    virtual ~D2AMpMenuResult();  // slot 0, 0x804C5CE8
    virtual bool Query();        // slot 1, 0x804C5D74
    virtual void Execute();  // slot 2, 0x804C68E0
    virtual void Draw();         // slot 3, 0x804C6E20
    virtual void OnOpen();       // slot 5, 0x804C66C8, name descriptive
    virtual void OnClose();      // slot 6, 0x804C66CC, name descriptive

    void Start();                       // 0x804C5E1C, name descriptive
    void SetState(int state);           // 0x804C5E9C, name descriptive: next state
    void ClearRaidText(int seconds);    // 0x804C6888, name descriptive: clears a text, the argument is not used
    void SetNewTitle(int exp, int, int);  // 0x804C7C34, name descriptive: texts of a new title
    bool IsFinished() const;            // 0x804C8204, name descriptive: nothing to wait for
    static void End();                  // 0x804C8740, name descriptive: deletes the instance

    void SetHideHelp(bool hideHelp) { mHideHelp = hideHelp; }  // 0x804D65A8
    int GetState() const { return mState; }           // 0x804D65C4
    bool IsRankUpEnd() const { return mRankUpTime < 0; }  // 0x804D65CC, name descriptive

private:
    enum {
        PLAYER_NUM = 3,  // players with their own window
        ARENA_NUM = 5,
        ROW_NUM = 8
    };

    void EndPrevState();  // 0x804C66D0, name descriptive: ends the previous state
    void SetTitleMark();  // 0x804C7408, name descriptive: places the mark of the title and the bar
    void SetOwnResult();  // 0x804C76EC, name descriptive: fills the window of the own player
    void SetRanking();   // 0x804C7D7C, name descriptive: fills the ranking
    void SetItemRanking();  // 0x804C822C, name descriptive: fills the ranking with the items
    // Inlined in Execute, one for each state; the names are descriptive.
    void UpdateRankPlayer();
    void UpdateRankTeam();
    void UpdateItem();

    atn::D2A_Task* mRaidBase;                        // +0x48, online_raid_result_base.d2a
    atn::D2A_Task* mFriendBase;                      // +0x4C, online_friend_result_base.d2a
    atn::D2A_Task* mRankBase;                        // +0x50, online_battlerank_base.d2a
    atn::D2A_Task* mItemBase;                        // +0x54, online_battlerank2_base.d2a
    atn::D2A_Task* mConnect;                         // +0x58, online_connect_base.d2a
    atn::D2A_Task* mPlayers[PLAYER_NUM];             // +0x5C, online_result.d2a
    atn::D2A_Task* mTimeUp;                          // +0x68, arena_timeup_xx.d2a
    atn::D2A_Task* mArena[ARENA_NUM];                // +0x6C, arena_win_xx.d2a, lose, draw, clear, failed
    atn::D2A_Task* mRankList[ROW_NUM];               // +0x80, online_battlerank_list.d2a
    atn::D2A_Task* mItemList[ROW_NUM];               // +0xA0, online_battlerank2_list.d2a
    atn::D2A_Task* mHelp;                            // +0xC0, online_info_check.d2a
    atn::D2A_Task* mItemMark;                        // +0xC4, online_item_mark.d2a
    atn::D2A_Task* mRankUp;                          // +0xC8, online_rankup_info.d2a
    int mPoints[PLAYER_NUM];                         // +0xCC, points before the match
    float mGauges[PLAYER_NUM];                       // +0xD8, 0.0 to 1.0, how much of the title is reached
    int mState;                                      // +0xE4
    int mPrevState;                                  // +0xE8
    int mUnkEC;                                      // +0xEC, cleared by every state, never read
    int mResult;                                     // +0xF0, MatchResult::mOutcome, index in mArena
    int mSkip;                                       // +0xF4, skips one Execute
    int mShown[PLAYER_NUM];                          // +0xF8, the window has a player
    bool mHideHelp;                                  // +0x104
    atn::D2A_TaskGroup<atn::D2A_Task*, 36> mLayouts;  // +0x108
    int mPosing;                                     // +0x19C, the character poses in STATE_ARENA
    int mTimeUpTime;                                 // +0x1A0
    int mRankUpTime;                                 // +0x1A4
};

}  // namespace MP

#endif  // MP_D2AMPMENURESULT_H
