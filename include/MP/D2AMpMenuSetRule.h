#pragma once
#ifndef MP_D2AMPMENUSETRULE_H
#define MP_D2AMPMENUSETRULE_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"

namespace MP {
class D2AMpMenuSetRule;
}

namespace MP {

// Online rule settings menu, sizeof 0xA0 (0x804CD97C). The class name is from RTTI.
// Member names are descriptive; method names are descriptive or keep their address.
// The names of the members without another source are descriptive.
class D2AMpMenuSetRule : public atn::Task {
public:
    static D2AMpMenuSetRule* GetInstance() { return instance_; }  // 0x804D5FDC, weak
    static D2AMpMenuSetRule* CreateInstance(atn::Task* parent);  // 0x804CD97C, name descriptive

    static D2AMpMenuSetRule* instance_;  // 0x8087F5F0, name descriptive as in the sister classes

    explicit D2AMpMenuSetRule(atn::Task* parent);
    virtual ~D2AMpMenuSetRule();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void OnOpen();  // name descriptive
    virtual void OnClose();  // name descriptive

    // Values of mState. The names are descriptive.
    enum {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_SELECT = 2,
        STATE_RESET = 3,  // asks whether to reset
        STATE_CLOSE = 4,
        STATE_END = 5,
        STATE_WAIT = 6  // waits for the others
    };

    void SetState(int state);  // 0x804CDE1C, name descriptive
    int GetInput(int count);  // 0x804CE2EC, name descriptive
    void UpdateSelect();  // 0x804CE61C, name descriptive
    // The texts at the two ends of the animation; with the direction -1 it runs from after to before.
    void SetRuleTexts(int item, int before, int after, int direction);  // 0x804CE82C, name descriptive
    void ReadRule();     // 0x804CECEC, name descriptive
    void ResetRule();    // 0x804CEF84, name descriptive
    void ApplyRule(int keepMode);  // 0x804CF078, name descriptive
    void End();  // 0x804CF190, name descriptive
    int GetState() const { return mState; }  // 0x804D6368

private:
    enum {
        ITEM_COUNT = 3
    };

    void PlaceRuleLists();
    void UpdateStart();  // inlined in Execute, the name is descriptive
    int GetComPlayerLimit();

    atn::D2A_Task* mRuleBase;                       // +0x48, online_rule_base.d2a
    atn::D2A_Task* mRuleList[ITEM_COUNT];           // +0x4C, option_rule_list.d2a
    atn::D2A_Task* mInfoBack;                       // +0x58, online_info_back.d2a
    int mState;                                     // +0x5C
    int mPrevState;                                 // +0x60
    int mSkipExecute;                               // +0x64, skips one Execute
    int mCursor;                                    // +0x68
    int mValues[ITEM_COUNT];                        // +0x6C, computer players; healer or teams; index of the time
    int mMode;                                      // +0x78, copy of Manager2::mGameMode
    atn::D2A_TaskGroup<atn::D2A_Task*, 8> mLayouts;  // +0x7C
};

}  // namespace MP

#endif  // MP_D2AMPMENUSETRULE_H
