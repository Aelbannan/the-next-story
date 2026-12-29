#pragma once
#ifndef GMK_MEETINGSPOT_H
#define GMK_MEETINGSPOT_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x118 (allocation in MeetingSpot::SetTask). Vtable 0x8078CFE8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class MeetingSpot : public GimmickCommon {
public:
    MeetingSpot(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo),
          mPoint(point),
          mMovePoint(0) {
        mState = 0;
        mLoadState = LOAD_STATE_FILE;
        for (int i = 0; i < 2; i++) {
            mChara[i] = 0;
            mLastChara[i] = 0;
        }
    }
    virtual ~MeetingSpot();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static MeetingSpot* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x803FC8D8

private:
    // Inlined into SetState; the name is descriptive.
    void SetCharaMotion(int index, int motionNo, float blend, int loop);
    CharaTask* FindNpc(CharaTask* exclude);      // 0x803FD0A0, name descriptive
    void SetState(int state);                    // 0x803FD328, name descriptive

    const gs::GimmickPoint* mPoint;  // +0xF4
    CharaTask* mChara[2];            // +0xF8
    CharaTask* mLastChara[2];        // +0x100
    int mActionState;                // +0x108
    int mMovePoint;                  // +0x10C
    int mStateTimer;                 // +0x110
    unsigned char mUnk114[4];        // +0x114, never used
};

}  // namespace gmk

#endif  // GMK_MEETINGSPOT_H
