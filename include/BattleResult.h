#ifndef BATTLE_RESULT_H
#define BATTLE_RESULT_H

#include "atn/Task.h"
#include "atn/static_vector.h"

namespace atn {
class D2A_Task;
class D2A_TaskInstance;
}  // namespace atn

// Experience and items of the members after a battle, sizeof 0x188. Vtable 0x80779CA8. Member names are descriptive.
class BattleResult : public atn::Task {
public:
    enum { MEMBER_MAX = 7 };

    // Values of mState, the names are descriptive.
    enum {
        STATE_OPEN = 0,
        STATE_SHOW = 1,
        STATE_CLOSE = 2,
        STATE_END = 3
    };

    // The experience counter and gauge of one member run from the first to the second value, sizeof 0x10.
    struct ExpCount {
        int mStart;        // +0x00
        int mEnd;          // +0x04
        float mStartRate;  // +0x08
        float mEndRate;    // +0x0C
    };

    explicit BattleResult(atn::Task* parent);  // 0x800EFFD8
    virtual ~BattleResult();                   // slot 0 0x800F015C
    virtual bool Query();                      // slot 1 0x800F01BC
    virtual void Execute();                    // slot 2 0x800F03C4
    virtual void Draw();                       // slot 3 0x800F0BC0

    static BattleResult* SetTask(atn::Task* parent);  // 0x800EFF68

    // 0x800F0D14, name descriptive: starts to show the result of Inventory::mMemberExps and mTreasures
    void Open(int type);
    void Hide();                 // 0x800F1378, name descriptive: hides it
    void ClearTreasures();       // 0x800F13B0, name descriptive: clears mTreasures

    // Inlined in BattleCharaTask::NotifyDefeat, the name is descriptive.
    void AddTreasure(int id) {
        if (mTreasures.size() < 2) {
            mTreasures.push_back(id);
        }
    }

    static BattleResult* instance_;  // 0x8087F040

private:
    int mState;                                       // +0x48
    int mType;                                        // +0x4C, 1: further to the left and the list stays open
    atn::D2A_Task* mName;                             // +0x50, ui_result_name_op.d2a
    atn::D2A_TaskInstance* mExp[MEMBER_MAX];          // +0x54, ui_result_exp_op.d2a
    atn::D2A_TaskInstance* mExpLoop[MEMBER_MAX];      // +0x70, ui_result_exp_loop.d2a
    atn::D2A_TaskInstance* mLevelUp[MEMBER_MAX];      // +0x8C, ui_result_LvUP_op_xx.d2a
    atn::D2A_TaskInstance* mLevelUpLoop[MEMBER_MAX];  // +0xA8, ui_result_LvUP_loop_xx.d2a
    int mIsLevelUp[MEMBER_MAX];                       // +0xC4
    unsigned int mMemberNum;                          // +0xE0
    int mTime;                                        // +0xE4, frames until it closes
    atn::static_vector<ExpCount, MEMBER_MAX> mExpCounts;  // +0xE8
    float mCountFrame;                                // +0x15C, 0 to 15 while the counters run
    int mHasItem;                                     // +0x160
    // Message for the second item, shown 30 frames later (0x800F08FC).
    int mItemId;                                      // +0x164, -1: none
    int mItemNum;                                     // +0x168
    int mItemSuccess;                                 // +0x16C

public:
    atn::static_vector<int, 2> mTreasures;            // +0x170, treasures that the script adds to the result
                                                      // (0x803A6C50)

private:
    atn::D2A_TaskInstance* mItem;                     // +0x17C, ui_result_item_op.d2a
    atn::D2A_TaskInstance* mItemLoop;                 // +0x180, ui_result_item_loop.d2a
};

#endif  // BATTLE_RESULT_H
