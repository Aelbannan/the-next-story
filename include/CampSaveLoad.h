#pragma once
#ifndef CAMPSAVELOAD_H
#define CAMPSAVELOAD_H

#include "GameLoadTask.h"
#include "GameSaveTask.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/LH_Binary.h"
#include "atn/LoadMotionSet.h"
#include "atn/SimpleArray.h"
#include "atn/Texture.h"
#include "std/basic_string.h"

class TutorialPopup;

namespace atn {
class D2A_Task;
}  // namespace atn

// Menu of the save slots: seventeen slots on up to three pages. sizeof 0x4D0. Constructor 0x80117B54, destructor
// 0x80117EF4, vtable 0x8077A030.
// Base of MenuSaveTask and MenuLoadTask.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class CampSaveLoad : public atn::Task {
public:
    // Values of mAccessType. Names descriptive, from UpdateSelect.
    enum {
        ACCESS_FILE = 0,    // saves or loads
        ACCESS_DELETE = 1,
        ACCESS_CLOSE = 2    // asks whether to close without saving
    };
    // sizeof 0x08. The name is from LastWorld_tools.rso, which has it just before StoryLog.
    struct ArrowAnime {
        atn::D2A_Task* mAnime;  // +0x00, save_arrow_l.d2a and save_arrow_r.d2a
        int mIsPlaying;         // +0x04, cleared by the constructor
    };

    // sizeof 0x18, destructor 0x80117E88. The name is from LastWorld_tools.rso, which has a SimpleArray of it;
    // the members have descriptive names.
    struct StoryLog {
        int mStart;          // +0x00, first place in the story with this text
        int mEnd;            // +0x04, the first place after it
        int mType;           // +0x08, 0 or the GameSaveDataHeader::mStoryLogNo that it belongs to
        std::wstring mText;  // +0x0C
    };

    typedef atn::D2A_TaskInstance Layout;

    // Values of mState. The names are descriptive.
    enum State {
        STATE_OPEN = 0,
        STATE_SELECT = 1,
        STATE_CONFIRM = 3,  // yes or no
        STATE_WARNING = 4,
        STATE_ACCESS = 5,  // saves, loads or deletes
        STATE_SAVED = 6,
        STATE_CLOSE = 7,
        STATE_LOADED = 8,
        STATE_DELETED = 9
    };

    enum { SLOT_NUM = 17, PAGE_SLOT_NUM = 8, COLUMN_NUM = 4 };

    explicit CampSaveLoad(atn::Task* parent);
    virtual ~CampSaveLoad();        // slot 0, 0x80117EF4
    virtual bool Query();           // slot 1, 0x80117FE4
    virtual void Execute();         // slot 2, 0x801185E0
    virtual void Draw();            // slot 3, 0x801189B4
    virtual void OnOpen();          // slot 5, 0x801191A0: the menu opens, name descriptive
    virtual void OnClose();         // slot 6, 0x801191A4: the menu closes, name descriptive

    void SetState(int state, int stateArg);  // 0x80119030, name descriptive: goes to another state
    void UpdateSelect();                   // 0x801191A8, name descriptive: STATE_SELECT
    void UpdateWarning();                  // 0x8011968C, name descriptive: STATE_WARNING
    void UpdateConfirm();                  // 0x8011979C, name descriptive: STATE_CONFIRM
    void UpdateAccess();                   // 0x8011999C, name descriptive: STATE_ACCESS
    void DrawSlotInfo();                   // 0x80119F0C, name descriptive: line with the data of the selected slot
    void DrawMessage();                    // 0x8011A4D0, name descriptive: question and warning
    void UpdateSlotPositions();            // 0x8011AD38, name descriptive: moves the slots
    void SetSlot(int slot, const GameSaveDataHeader& header);      // 0x8011B018, name descriptive: fills a slot
    // 0x8011B3D8, name descriptive: moves the cursor of a question
    void MoveConfirmCursor(int loop);
    // 0x8011B570, name descriptive: moves the cursor of the slots
    void MoveSlotCursor();
    void ReadStoryLogs(const wchar_t* text, unsigned int length);  // 0x8011B8D4, name descriptive
    int IsAutoSaveNewer(int slot);  // 0x8011BBD0, name descriptive: slot 0 (the automatic save) is newer than this one

    // Inlined everywhere; the names are descriptive.
    GameSaveLoadCommon* GetSaveLoadTask() {
        if (mIsLoad == 0) {
            return mSaveTask;
        }
        return mLoadTask;
    }
    const GameSaveDataHeader& GetHeader(int slot) { return GetSaveLoadTask()->GetHeader(slot); }
    void UpdateSlot();
    const wchar_t* FindStoryLog(int type, int story);
    const wchar_t* GetStoryLog(const GameSaveDataHeader& header);
    int GetPageNum() const { return (mIsLoad == 1) + 2; }  // page 2 only to load
    bool IsLastPage() const;

    int mIsLoad;                            // +0x48, 0 save, 1 load
    GameSaveTask* mSaveTask;                             // +0x4C, 0x80117B98
    GameLoadTask* mLoadTask;                             // +0x50, 0x80117BA4
    int mQueryStep;                         // +0x54, 0x80117BA8
    atn::D2A_Task* mNewMapLoop;             // +0x58, /data/d2anime/ui_event_icon_new_map_loop.d2a
    atn::D2A_Task* mSaveInfoBar;            // +0x5C, /data/d2anime/save_info_bar.d2a
    atn::D2A_Task* mCampInfo;               // +0x60, /data/d2anime/camp_info.d2a
    atn::D2A_Task* mCampInfo2;              // +0x64, /data/d2anime/camp_info2.d2a
    atn::D2A_Task* mCampInfo5;              // +0x68, /data/d2anime/camp_info5.d2a
    atn::D2A_Task* mCampCursor;             // +0x6C, /data/d2anime/camp_cursor.d2a
    atn::D2A_Task* mSelect;                 // +0x70, 0x80118244: file save_select.d2a
    atn::D2A_Task* mSlotLayouts[8];         // +0x74, loop to 9 at 0x80119650: the layouts of the slots
    atn::D2A_Task* mSelectIcon[8];          // +0x94, /data/d2anime/save_select_icon.d2a
    atn::D2A_Task* mSelectNodata[8];        // +0xB4, /data/d2anime/save_select_nodata.d2a
    int mIsClear[8];                        // +0xD4, loop to 8 at 0x80117DC4: the
                                            // save data is from after the end of the game
    Layout* mSelectClear[8];                // +0xF4, loop to 8 at 0x80117DB4: file save_select_clear.d2a
    atn::D2A_Task* mSelectIcon2;            // +0x114, /data/d2anime/save_select_icon2.d2a
    ArrowAnime mArrows[2];                  // +0x118, elements of 0x8 bytes: the arrows of the pages
    int mSlot;                              // +0x128, selected slot
    int mColumn;                            // +0x12C, column of the cursor
    int mRow;                               // +0x130, row of the cursor
    int mPage;                              // +0x134, page; page 2 is slot 0 alone
    int mIsLoaded;                          // +0x138, 0x80117BB0: 1 when everything is loaded
    int mState;                             // +0x13C, State
    int mLastState;                         // +0x140, the State before
    int mStateArg;                          // +0x144, 0x80119054: argument of SetState
    int mAnswer;                            // +0x148, 0x80117BB8: answer of the question
    int mAccessFrame;                       // +0x14C, 0x80119140: frames of the access to the save data
    int mIsSaved;                           // +0x150, 0x80117BBC: the game has been saved or loaded
    int mCursor;                            // +0x154, 0x80117BC0: cursor of the question
    int mCursorNum;                         // +0x158, 0x80117BC4: number of answers
    int mUnk15C;                            // +0x15C, 0x80117BC8, only set by the constructor
    int mUnk160;                            // +0x160, 0x80117BCC, only set by the constructor
    int mWarningFrame;                      // +0x164, 0x80117BD0: variable "dispWarning"
    int mUnk168;                            // +0x168, 0x80117BD4, only set by the constructor
    int mAccessType;                        // +0x16C, 0x80117BD8: ACCESS_FILE, ACCESS_DELETE or ACCESS_CLOSE
    int mWarning;                           // +0x170, 0x80117BDC: number of the warning
    int mIsTutorialShown;                   // +0x174, 0x80117BE0: mTutorialPopup was shown
    TutorialPopup* mTutorialPopup;          // +0x178, 0x80117C70: class TutorialPopup (RTTI)
    atn::Texture mMapTextures[17];      // +0x17C, array built at 0x80117BE4, 0x30-byte elements
    atn::MotionSetRefHolder mPreload;       // +0x4AC, counted reference to /preload/saveload.pk (0x80117C30, released
                                            // by atn::MotionSetRefHolder::Release)
    int mFromSelectMember;                  // +0x4B0, 0x80117BF4: opened by SelectMember:
                                            // GameTask keeps its menu when it closes
    int mIgnoreNewerAutoSave;               // +0x4B4, 0x80117BF8: the player loads although the auto save is newer
    atn::LH_Binary mStoryLogFile;           // +0x4B8, constructed at 0x80117BFC: the csv file of the story log
    atn::SimpleArray<StoryLog> mStoryLogs;  // +0x4C0, destroyed at 0x80117F3C; the element name is from
                                            // LastWorld_tools.rso (inferred)
    float mLogScroll;                       // +0x4C8, 0x80117E18: scroll position of the story log
    unsigned char mUnk4CC[0x4];             // +0x4CC, never used
};

#endif  // CAMPSAVELOAD_H
