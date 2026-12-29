#pragma once
#ifndef SELECTMEMBER_H
#define SELECTMEMBER_H

#include "atn/Task.h"
#include "atn/static_vector.h"

namespace atn {
class D2A_Task;
template <int VAR_MAX, int TEXT_MAX>
class D2A_TaskInstanceBase;
}  // namespace atn

// sizeof 0xD0. Creator 0x80571630, constructor 0x805716B4, destructor 0x80571804, vtable 0x80795850.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class SelectMember : public atn::Task {
public:
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_INIT = 0,
        STATE_CLOSE = 1,
        STATE_SELECT = 2,
        STATE_CONFIRM = 3,
        STATE_ASK_SAVE = 4,
        STATE_SAVE = 5      // until MenuSaveTask is closed
    };
    // sizeof 0x8. The type name is descriptive.
    struct Member {
        Member() : mPlayerType(0), mIsSelected(0), mIsFixed(0) {}
        Member(int playerType, unsigned char isSelected, unsigned char isFixed)
            : mPlayerType(playerType), mIsSelected(isSelected), mIsFixed(isFixed) {}

        int mPlayerType;       // +0x00, 0x80571724
        unsigned char mIsSelected;  // +0x04, 0x80571704: the member is chosen
        unsigned char mIsFixed;  // +0x05, 0x80571708: the member cannot be taken out
    };

    static SelectMember* SetTask(atn::Task* parent, int placeId, bool askSave);  // 0x80571630, name descriptive
    SelectMember(atn::Task* parent, int placeId, bool askSave);
    virtual ~SelectMember();     // slot 0, 0x80571804
    virtual bool Query();        // slot 1, 0x8057185C
    virtual void Execute();  // slot 2, 0x80571980
    virtual void Draw();         // slot 3, 0x80571A2C

    int IsDecided() const { return mIsDecided; }  // inlined in GameTask::Execute, the name is descriptive
    void SetState(int state);     // 0x80571C68, name descriptive
    void UpdateSelect();          // 0x80571DBC, name descriptive
    void UpdateConfirm();         // 0x80571FDC, name descriptive
    void UpdateAskSave();           // 0x80572198, name descriptive
    void MakeMemberList();        // 0x80572294, name descriptive
    void SetLayouts();            // 0x80572454, name descriptive

    atn::D2A_Task* mSelectBase;                   // +0x48, /data/d2anime/member_select_base.d2a
    atn::D2A_TaskInstanceBase<32, 8>* mSelectList[7];  // +0x4C, loop to 7 at 0x80571798: file member_select_list.d2a
    atn::D2A_Task* mSelectInfo;                   // +0x68, /data/d2anime/member_select_info.d2a
    atn::static_vector<Member, 7> mMembers;       // +0x6C, count and elements of 0x8 bytes: the members
    int mMemberMax;                               // +0xA8, 0x805717D8: variable "memberMax"
    int mCursor;                                  // +0xAC, 0x80571744
    int mIsDecided;                               // +0xB0, 0x80571750
    bool mAskSave;                                // +0xB4, 0x80571758: asks whether the game is to be saved
    int mPlaceId;                                 // +0xB8, 0x8057175C: place to go to
    int mState;                                   // +0xBC, 0x805717E0
    int mLastState;                               // +0xC0, 0x80571C88: the state before
    int mInfoCursor;                              // +0xC4, 0x80571760: cursor of mSelectInfo
    int mUnkC8;                                   // +0xC8, 0x80571764, only set by the constructor
    unsigned char mUnkCC[0x4];                    // +0xCC, never used
};

#endif  // SELECTMEMBER_H
