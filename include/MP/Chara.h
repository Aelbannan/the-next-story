#pragma once
#ifndef MP_CHARA_H
#define MP_CHARA_H

#include "BattleTask.h"
#include "EnemyTask.h"
#include "EventHookList.h"

namespace MP {

// Character that is controlled by another console. The only instance is that for EnemyTask, created in
// MP::Manager2::CreateGameTask with the constructor inlined: sizeof 0x14B8, vtable 0x80791570.
// The names of the members are descriptive, unless a comment says something else.
template <typename T>
class Chara : public T {
public:
    // Inlined in MP::Manager2::CreateGameTask.
    Chara(atn::Task* parent, int charaId) : T(parent, charaId), mIsActivated(0), mIsDefeatEnded(0) {
        mRemote = 1;
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->AddChara(this);
        }
        mStatus.mLife = 0;
        mPosition = atn::Vector3(10000.0f, 10000.0f, -10000.0f);
    }

    virtual ~Chara() {}          // slot 0, 0x804FC52C
    virtual bool Query() { return IsLoading() == 0; }  // slot 1, 0x804FC584
    virtual void Execute() {                           // slot 2, 0x804FC5AC
        if (mIsActivated == 0) {
            Activate();
            mIsActivated = 1;
        }
        if (IsPausedTask()) {
            return;
        }
        if (IsDead() && mActionMode != ACTION_MODE_DEAD) {
            mActionMode = ACTION_MODE_DEAD;
        }
        if (!mIsComPlayer || mActionMode == ACTION_MODE_DEAD) {
            if (mIsComPlayer && !GetRemote() && mCtrlMode != CONTROL_MODE_PROGRAM) {
                mRemote = 1;
            }
            if (mActionMode == ACTION_MODE_DEAD) {
                if (!IsControlEnd() && mIsDefeatEnded == 0) {
                    ControlAction();
                    mReviveTime = 0;
                } else if (mReviveTime == 0) {
                    EventHookList::GetInstance()->Call(EventHookList::EVENT_DEFEAT, this, 0);
                    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                    SetTaskPause(1);
                    mIsDefeatEnded = 1;
                    mReviveTime = 1;
                }
            } else {
                mIsDefeatEnded = 0;
            }
            UpdateStatus();
            UpdateArmsEfp(mMainArms);
            if (mSubArms != 0) {
                UpdateArmsEfp(mSubArms);
            }
            Update();
        } else {
            mIsDefeatEnded = 0;
            ExecuteChara();
        }
    }
    virtual void Draw() { DrawRegister(); }  // slot 3, 0x804FC7E0

    static Chara* SetTask(atn::Task* parent, int charaId) {
        if (parent != 0) {
            return new (MEMORY_TAG_3, "", "", 0) Chara(parent, charaId);
        }
        return 0;
    }

private:
    int mIsActivated;    // +0x14B0, the first Execute has run
    int mIsDefeatEnded;  // +0x14B4, the defeat is reported and the task paused
};

}  // namespace MP

#endif  // MP_CHARA_H
