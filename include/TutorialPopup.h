#pragma once
#ifndef TUTORIALPOPUP_H
#define TUTORIALPOPUP_H

#include "atn/LH_Binary.h"
#include "atn/Task.h"
#include "boost/array.h"

class CharaTask;

namespace atn {
class D2A_Task;
}  // namespace atn

namespace db {
struct TutorialInfo;
}  // namespace db

// Small tutorial at the edge of the screen while the game goes on. sizeof 0xB8.
// SetTask and PageInfo are in LastWorld_tools.rso, the names of the members are descriptive.
class TutorialPopup : public atn::Task {
public:
    // sizeof 0x10.
    struct PageInfo {
        // Values of mType. Names descriptive.
        enum {
            TYPE_NORMAL = 0,
            TYPE_WAIT = 1,           // waits for the character
            TYPE_MANUAL_ATTACK = 2  // only for the setting manual attack
        };
        PageInfo() : mUsed(0) {}

        int mUsed;               // +0x00
        atn::D2A_Task* mLayout;  // +0x04
        float mFrame;            // +0x08, how long the page stays
        int mType;               // +0x0C, TYPE_
    };

    enum State {
        STATE_LOAD = 0,
        STATE_OPEN = 1,
        STATE_WAIT = 2,
        STATE_CLOSE = 3,
        STATE_END = 4
    };

    static TutorialPopup* SetTask(atn::Task* parent, int id, CharaTask* chara);  // 0x805BC6CC

    TutorialPopup(atn::Task* parent, int id, CharaTask* chara);  // 0x805BC740
    virtual ~TutorialPopup();    // slot 0, 0x805BD450
    virtual bool Query();        // slot 1, 0x805BC9F4
    virtual void Execute();  // slot 2, 0x805BCD00

    void ParseFile();    // 0x805BCF08, name descriptive: reads the pages from the file
    void NextPage();     // 0x805BD29C, name descriptive: goes to the next page
    bool IsWaiting() const;  // inlined in TutorialPopup::Execute, the name is descriptive

    int mId;                           // +0x48
    const db::TutorialInfo* mInfo;     // +0x4C
    CharaTask* mChara;                 // +0x50, may be null
    float mTimer;                      // +0x54
    int mState;                        // +0x58, State
    atn::LH_Binary mFile;              // +0x5C
    int mLoading;                      // +0x64, mFile is loading
    boost::array<PageInfo, 4> mPages;  // +0x68
    int mPage;                         // +0xA8
    float mTimerStep;                  // +0xAC, 0.65: step of mTimer
    atn::D2A_Task* mShadow;            // +0xB0, tips_shd.d2a, the shadow
};

#endif  // TUTORIALPOPUP_H
