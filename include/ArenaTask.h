#pragma once
#ifndef ARENATASK_H
#define ARENATASK_H

#include "GameTask.h"
#include "atn/D2A_Task.h"
#include "atn/Task.h"
#include "atn/static_vector.h"

class CharaTask;

// Match of the arena: counts the kills of both teams and shows the count down and the result. sizeof 0x3E8
// (allocation in ArenaTask::SetTask), constructor 0x80043214, primary vtable 0x80777358.
// The names of the members are descriptive, unless a comment says something else.
class ArenaTask : public atn::Task {
public:
    // Values of mResult. Names from the layouts arena_win_xx.d2a and so on that they show.
    enum {
        RESULT_START = 1,  // arena_ready_go_xx.d2a
        RESULT_WIN = 2,
        RESULT_LOSE = 3,
        RESULT_DRAW = 4
    };
    // Values of mRule. Names descriptive.
    enum { RULE_POINTS = 0, RULE_NO_REVIVAL = 1 };  // enemies come back and the defeats are counted, or not
    // Values of mState. Names descriptive.
    enum { STATE_WAIT = 0, STATE_MATCH = 1, STATE_END = 2 };
    // Element of mMembers, sizeof 0x14. The names of this and the next type are descriptive.
    struct Member {
        // Bit of mFlag. The name is descriptive.
        enum {
            FLAG_NEEDS_START_POINT = 1  // until a new one has been selected
        };
        Member() : mTask(0), mKillNum(0), mDeathNum(0), mFlag(0), mStartPoint(0) {}

        CharaTask* mTask;                              // +0x00
        int mKillNum;                                  // +0x04: incremented by ArenaTask::NotifyDefeat
        int mDeathNum;                                 // +0x08: incremented by NotifyDefeat for the character that fell
        unsigned int mFlag;                            // +0x0C: bit 0 until a new start point has been selected
        const gs::WarpPoint* mStartPoint;     // +0x10: removed from mStartPoints while it is in use
    };

    // Range of message numbers, sizeof 8 (0x80043D58).
    struct MessageRange {
        MessageRange() : mFirst(0), mLast(0) {}
        MessageRange(int first, int last) : mFirst(first), mLast(last) {}

        int mFirst;  // +0x00
        int mLast;   // +0x04
    };

    static ArenaTask* SetTask(atn::Task* parent);     // 0x8004318C, creates the instance when needed
    static int IsArenaMap(int mapType, int mapId, int mapSubId);  // 0x800431F4, name descriptive

    explicit ArenaTask(atn::Task* parent);
    virtual ~ArenaTask();        // slot 0, 0x800434A8
    virtual bool Query();        // slot 1, 0x80043508
    virtual void Execute();  // slot 2, 0x8004350C
    virtual void Draw();         // slot 3, 0x800437A4

    void InitMembers();                                           // 0x80043A24, name descriptive
    void Start();                                                 // 0x80043B34, name descriptive
    void Finish();                                                // 0x80043BDC, name descriptive
    void NotifyDefeat(int type, CharaTask* attacker, CharaTask* target);  // 0x80043BF4, name descriptive
    void OpenMessage(int index);  // 0x80043D58, name descriptive

    Member* FindMember(const CharaTask* chara) {
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            Member* member = &mMembers[i];
            if (member->mTask == chara) {
                return member;
            }
        }
        return 0;
    }

    static ArenaTask* instance_;  // 0x8087EE78

    int mState;                // +0x048: STATE_
    GameScene* mScene;  // +0x04C: copied from GameTask +0x10D8 by ArenaTask::InitMembers
    int mUnk50;                // +0x050, only set by the constructor
    int mUnk54;                // +0x054, only set by the constructor
    int mRule;                 // +0x058: RULE_, set by an event script
    int mUnk5C;                // +0x05C: value 2 of the script commands that get and set the arena values
    atn::static_vector<Member, 16> mMembers;                             // +0x060
    atn::static_vector<const gs::WarpPoint*, 64> mStartPoints;  // +0x1A4: ids from 50000 on
    int mEnemyDeathNum;                                                  // +0x2A8: deaths of the team with number 2
    int mAllyDeathNum;                                                   // +0x2AC: deaths of the other team
    int mFlashTimer;                                                     // +0x2B0: 15 after a kill
    int mResult;                                                         // +0x2B4: RESULT_, selects the layout
    atn::D2A_Task* mLayouts[4];                                          // +0x2B8: names at 0x80730DD0
    int mStartLayout;                                                    // +0x2C8: 1 until the layout has started
    atn::static_vector<MessageRange, 8> mMessages[4];                    // +0x2CC
    int mKillSe;                                                         // +0x3DC: index into 0x80730DF0
    int mEnableMessage;                                                  // +0x3E0: tested by ArenaTask::OpenMessage
};

#endif  // ARENATASK_H
