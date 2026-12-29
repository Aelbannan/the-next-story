#pragma once
#ifndef TUTORIALTASK_H
#define TUTORIALTASK_H

#include "atn/Camera.h"
#include "atn/LH_Binary.h"
#include "atn/Motion.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/VideoTHP.h"
#include "boost/array.h"

class CharaTask;

namespace atn {
class D2A_Task;
}  // namespace atn

namespace db {
struct TutorialInfo;
}  // namespace db

// Full screen tutorial: up to four pages with a layout, a motion of the player or a movie. sizeof 0x5C8.
// SetTask, Start and PageInfo are in LastWorld_tools.rso, the names of the members are descriptive.
class TutorialTask : public atn::Task {
public:
    // sizeof 0x4C.
    struct PageInfo {
        // 0x805BA11C
        PageInfo() : mUsed(0), mLayout(0), mVideo(0), mMovieLayout(0) {}
        ~PageInfo();  // 0x805B9ECC

        int mUsed;                     // +0x00
        atn::D2A_Task* mLayout;        // +0x04
        atn::Motion mMotion;           // +0x08
        float mMotionFrame;            // +0x14
        atn::Vector3 mCameraPosition;  // +0x18, relative to the character
        atn::Vector3 mCameraTarget;    // +0x24
        float mAngleOfView;            // +0x30, radians
        int mType;                     // +0x34, 1: depends on the controller setting (TutorialTask::StartPage)
        float mLoopFrame;              // +0x38, the layout goes back and forth around it (TutorialTask::Execute)
        atn::VideoTHP* mVideo;         // +0x3C
        atn::D2A_Task* mMovieLayout;   // +0x40, drawn with the movie
        int mFirstTextNo;              // +0x44, number of the first text of the movie
        int mSecondTextNo;             // +0x48, number of the second text of the movie
    };

    enum State {
        STATE_LOAD = 0,
        STATE_PAGE = 1,       // a page is shown
        STATE_NEXT_PAGE = 2,  // waits until the next page starts
        STATE_CLOSE = 3,      // the page closes
        STATE_END = 4
    };

    // Gets the fades at the end of a page instead of GameTask. The names are descriptive.
    struct FadeCaptureReceiver {
        virtual void SetFadeCaptureLayer(int type) = 0;               // slot 0, 0x805BB598 of GameTask
        // slot 1, GameTask 0x8037529C, name descriptive
        virtual void StartFadeCapture(int colorStart, int colorEnd, int start, int hold, int duration) = 0;
    };

    static TutorialTask* SetTask(atn::Task* parent, int id, CharaTask* chara);  // 0x805B9F54

    TutorialTask(atn::Task* parent, int id, CharaTask* chara);  // 0x805B9FC8
    virtual ~TutorialTask();     // slot 0, 0x805BD3B0
    virtual bool Query();        // slot 1, 0x805BA16C
    virtual void Execute();  // slot 2, 0x805BAC18
    virtual void Draw();         // slot 3, 0x805BB5A0

    void Start(const atn::Camera& camera);  // 0x805BA358
    void StartPage();                       // 0x805BA938, name descriptive: starts the current page
    void ParseFile();                       // 0x805BB658, name descriptive: reads the pages from the file
    void ClosePage();                       // 0x805BBD80, name descriptive: closes the page and goes to the next one
    void FindFreePlace();                   // 0x805BC1C4, name descriptive: looks for a free place for the character

    int mId;                            // +0x48
    const db::TutorialInfo* mInfo;      // +0x4C
    CharaTask* mChara;                  // +0x50, may be null
    atn::Vector3 mPosition;             // +0x54, of the character
    atn::Vector3 mRotation;             // +0x60
    atn::Vector3 mNextPosition;         // +0x6C
    atn::Vector3 mNextRotation;         // +0x78
    float mTimer;                       // +0x84
    int mState;                         // +0x88, State
    atn::Camera mCamera;                // +0x8C, at the start of the page
    atn::Camera mNextCamera;            // +0x280
    boost::array<PageInfo, 4> mPages;   // +0x474
    atn::LH_Binary mFile;               // +0x5A4
    int mLoading;                       // +0x5AC, mFile is loading
    int mPage;                          // +0x5B0
    int mIsManualAttack;                    // +0x5B4, the setting is manual attack
    FadeCaptureReceiver* mFadeCaptureReceiver;  // +0x5B8, gets the fades instead of GameTask
    int mShowHelp;                      // +0x5BC, shows the help for the buttons
    int mIsMovieShown;                  // +0x5C0, the movie has been shown once
};

#endif  // TUTORIALTASK_H
