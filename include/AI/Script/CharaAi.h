#ifndef AI_SCRIPT_CHARAAI_H
#define AI_SCRIPT_CHARAAI_H

#include "atn/Vector3.h"

class CharaTask;

// State a script reads. AIManager refills it before each call, and it copies the
// result block back afterwards.
// The names of the members are descriptive, unless a comment says something else.
struct ScriptInput {
    CharaTask* mSelf;            // +0x00
    int mState;                  // +0x04
    int mOrderDone;              // +0x08
    int mStateTime;              // +0x0C
    atn::Vector3 mPosition;      // +0x10
    float mTargetDistance;       // +0x1C (9999 without a target)
    CharaTask* mTarget;          // +0x20
    float mGuardTargetDistance;  // +0x24
    CharaTask* mGuardTarget;     // +0x28
    int mHasTargetGimmick;       // +0x2C, is there a gimmick to use
    int mNearRange;              // +0x30, db::AITable::mNearRange
    int mMiddleRange;            // +0x34, db::AITable::mMiddleRange
    int mFarRange;               // +0x38, db::AITable::mFarRange
    int mBattleMoveRange;        // +0x3C
    int mBattleMoveRange1;       // +0x40, db::AITable::mBattleMoveRange1
    int mBattleMoveRange2;       // +0x44, db::AITable::mBattleMoveRange2
    int mHideFrameMean;          // +0x48, db::AITable::mHideFrameMean
    int mHideFrameWidth;         // +0x4C, db::AITable::mHideFrameWidth
    int mBattleMoveWaitMean;     // +0x50, db::AITable::mBattleMoveWaitMean
    int mBattleMoveWaitWidth;    // +0x54, db::AITable::mBattleMoveWaitWidth
    int mHpPercent;              // +0x58
    int mMpPercent;              // +0x5C
    int mStartMovePoint;         // +0x60, number of the MovePoint at the start
    int mHidePoint;              // +0x64, number of a HidePoint
    int mArmsNo;                 // +0x68, number of the arms
    int mBattleMode;             // +0x6C
    int mUnk70;                  // +0x70, never used
    int mUnk74;                  // +0x74, never used
    int mParam[11];              // +0x78 (scripts use 1 to 9)
    int mVar[25];                // +0xA4
    int mGlobalVar[25];          // +0x108, label "G%02d"
    CharaTask* mChara[5];        // +0x16C
};

// State a script writes.
// The names of the members are descriptive, unless a comment says something else.
struct ScriptOutput {
    int mChanged;             // +0x00
    int mState;               // +0x04
    int mHidePoint;           // +0x08
    int mArmsNo;              // +0x0C
    int mBattleMode;          // +0x10
    int mVar[25];             // +0x14 (scripts use 1 to 20)
    int mGlobalVar[25];       // +0x78, label "G%02d"
    CharaTask* mChara[5];     // +0xDC
};

struct ScriptCharas {
    CharaTask* mPlayer;       // +0x00
    CharaTask* mFound;        // +0x04
    CharaTask* mList[16];     // +0x08
};

extern ScriptInput gScriptInput;
extern ScriptOutput gScriptOutput;
extern ScriptCharas gScriptCharas;

ScriptInput* GetScriptInput();  // 0x8001C260, name descriptive
ScriptOutput* GetScriptOutput();  // 0x8001C26C, name descriptive
ScriptCharas* GetScriptCharas();  // 0x8001C278, name descriptive

namespace AI {
namespace Script {

// One AI script. StateNN handles state NN and returns the next state, or -1 to stay; StateCommon runs before every
// state but 00 and may replace it. The method names are descriptive.
class CharaAi {
public:
    virtual int State00() = 0;
    virtual int State01() { return -1; }
    virtual int State02() { return -1; }
    virtual int State03() { return -1; }
    virtual int State04() { return -1; }
    virtual int State05() { return -1; }
    virtual int State06() { return -1; }
    virtual int State07() { return -1; }
    virtual int State08() { return -1; }
    virtual int State09() { return -1; }
    virtual int State10() { return -1; }
    virtual int State11() { return -1; }
    virtual int State12() { return -1; }
    virtual int State13() { return -1; }
    virtual int StateCommon() { return -1; }
};

}  // namespace Script
}  // namespace AI

void CreateScripts();                                // 0x8001C284, name descriptive: makes the scripts
void DeleteScripts();                                // 0x8001E730, name descriptive: deletes them
AI::Script::CharaAi* FindScript(const char* name);   // 0x8001EA18, name descriptive: finds one
int RunScriptState(AI::Script::CharaAi* ai, int state);  // 0x8001ECD0, name descriptive

#endif  // AI_SCRIPT_CHARAAI_H
