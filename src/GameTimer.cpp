#include "GameTimer.h"

#include "GameTask.h"
#include "MemoryTag.h"

GameTimer* GameTimer::instance_;

GameTimer* GameTimer::SetTask(atn::Task* parent) {
    if (parent && !instance_) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) GameTimer(parent);
    }
    return instance_;
}

GameTimer::~GameTimer() {
    instance_ = 0;
}

bool GameTimer::Query() {
    return IsChildTaskAllQueried() != 0;
}

void GameTimer::Execute() {
    if (mState == STATE_RUNNING) {
        if (mCountDown) {
            mTime = mTime - 1 > mEndTime ? mTime - 1 : mEndTime;
        } else {
            mTime = mTime + 1 < mEndTime ? mTime + 1 : mEndTime;
        }
    }

    if (GameTask::instance_) {
        GameTask::instance_->SetTimerActive(mState != STATE_STOPPED);
        GameTask::instance_->SetTimerTime(mTime);
    }
}

void GameTimer::Draw() {}

void GameTimer::Start(int time, int countDown) {
    mCountDown = countDown;
    if (countDown) {
        mTime = time;
        mEndTime = 0;
    } else {
        mTime = 0;
        mEndTime = time;
    }
    mState = STATE_RUNNING;
}

void GameTimer::SetPause(int pause) {
    if (pause && mState == STATE_RUNNING) {
        mState = STATE_PAUSED;
    } else if (!pause && mState == STATE_PAUSED) {
        mState = STATE_RUNNING;
    }
}

void GameTimer::Stop() {
    mState = STATE_STOPPED;
}

void GameTimer::AddTime(int time) {
    mTime += time;
    if (!mCountDown) {
        mTime = mTime < mEndTime ? mTime : mEndTime;
    }
}

void GameTimer::SubTime(int time) {
    mTime -= time;
    if (mCountDown) {
        mTime = mTime > mEndTime ? mTime : mEndTime;
    }
}

void GameTimer::Load() {
    if (GameTask::instance_) {
        mTime = GameTask::instance_->GetTimerTime();
        mEndTime = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_TIMER_END);
        unsigned int state = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_TIMER_STATE);
        mState = state >> 16;
        mCountDown = (state & 0xFFFF) != 0;
    }
}

void GameTimer::Save() {
    if (GameTask::instance_) {
        GameTask::instance_->SetTimerTime(mTime);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_TIMER_END, mEndTime, 0);
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_TIMER_STATE, (mState << 16) | (mCountDown & 0xFFFF), 0);
    }
}
