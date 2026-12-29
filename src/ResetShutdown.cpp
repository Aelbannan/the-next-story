#include "ResetShutdown.h"

#include <revolution/GX.h>
#include <revolution/HBM.h>
#include <revolution/OS.h>
#include <revolution/VI.h>

#include "Config.h"
#include "ErrorManager.h"
#include "HomeButtonMenu.h"
#include "MemoryTag.h"
#include "atn/FadeColor.h"
#include "atn/NandManager.h"
#include "atn/Pad.h"
#include "atn/SequenceControl.h"
#include "atn/Task.h"
#include "main.h"

ResetShutdown* ResetShutdown::instance_;

inline void ResetShutdown::StopGame() {
    if (ErrorManager::instance_ != 0) {
        ErrorManager::instance_->mIsStopped = 1;
    }
    if (atn::SequenceControl::m_pSequenceControl != 0) {
        atn::SequenceControl::m_pSequenceControl->SetTaskPause(1);
    }
    if (HomeButtonMenu::instance_ != 0) {
        HomeButtonMenu::instance_->mIsEnabled = 0;
        HomeButtonMenu::instance_->mIsIconEnabled = 0;
    }
}

inline void ResetShutdown::StartFade() {
    if (gRootTask != 0 && ErrorManager::instance_ != 0 && !ErrorManager::instance_->IsLoading()) {
        mFade = atn::FadeColor::SetTask(gRootTask, 20, 0, 0xFF000000);
        mFade->SetHold(300000);
        mFade->mDepth = -1000000.0f;
        mFade->mDrawOnTop = 1;
        mFade->mActive = 1;
        StopGame();
    } else {
        mNoFade = 1;
    }
    OSSetResetCallback(0);
    OSSetPowerCallback(0);
}

inline void ResetShutdown::RequestShutdown() {
    if (mIsSaving) {
        mShutdownPending = 1;
        return;
    }
    mShutdownRequest = 1;
    StopGame();
}

// 0x80570B4C, name descriptive: the reset button was pressed
static void OnResetButton() {
    ResetShutdown::instance_->RequestRestart(0);
}

// 0x80570BD4, name descriptive: the power button was pressed
static void OnPowerButton() {
    ResetShutdown::instance_->RequestShutdown();
}

ResetShutdown::ResetShutdown()
    : mRestartRequest(0), mShutdownRequest(0), mIsImmediate(0), mMenuRequest(0), mDataManagerRequest(0), mIsBlackOut(0),
      mFade(0), mIdleFrame(0), mNoFade(0), mIsSaving(0), mRestartPending(0), mShutdownPending(0) {
    OSSetResetCallback(OnResetButton);
    OSSetPowerCallback(OnPowerButton);
}

void ResetShutdown::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ResetShutdown;
    }
}

void ResetShutdown::Update() {
    int error;
    if (!mIsSaving) {
        if (mRestartPending) {
            mRestartPending = 0;
            RequestRestart(0);
        }
        if (mShutdownPending) {
            mShutdownPending = 0;
            RequestShutdown();
        }
    }

    if (mIsBlackOut) {
        if (mRestartRequest && mIsImmediate && !atn::NandManager::instance_->IsProcessing(error)) {
            OSRestart(0);
        }
        return;
    }

    if (mNoFade || mFade != 0) {
        if (mFade != 0 && HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->IsOpen()) {
            // The tasks do not run while the home button menu is open.
            mFade->SetDrawnTask();
            mFade->UpdateFade();
        }
        if (mNoFade || (mFade != 0 && mFade->mTime > mFade->mDuration)) {
            if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
                return;
            }
            VISetPreRetraceCallback(0);
            VISetPostRetraceCallback(0);
            GXSetBreakPtCallback(0);
            VISetBlack(TRUE);
            VIFlush();
            VIWaitForRetrace();
            if (mRestartRequest) {
                OSRestart(0);
            } else if (mMenuRequest) {
                OSReturnToMenu();
            } else if (mDataManagerRequest) {
                OSReturnToDataManager();
            } else {
                OSShutdownSystem();
            }
        }
        return;
    }

    if (mRestartRequest) {
        if (HomeButtonMenu::instance_ != 0 && (HomeButtonMenu::instance_->mState == HomeButtonMenu::STATE_OPEN ||
                                               HomeButtonMenu::instance_->mState == HomeButtonMenu::STATE_END)) {
            if (mIsImmediate) {
                if (!atn::NandManager::instance_->IsProcessing(error)) {
                    OSRestart(0);
                }
            } else {
                HBMStartBlackOut();
                mIsBlackOut = 1;
                OSSetResetCallback(0);
                OSSetPowerCallback(0);
                StopGame();
            }
        } else {
            StartFade();
        }
    } else if (mMenuRequest) {
        if (mIsImmediate) {
            if (!atn::NandManager::instance_->IsProcessing(error)) {
                OSReturnToMenu();
            }
        } else {
            StartFade();
        }
    } else if (mDataManagerRequest) {
        StartFade();
    } else if (mShutdownRequest) {
        StartFade();
    }

    if (atn::Pad::instance_ != 0) {
        mIdleFrame++;
        if (atn::Pad::instance_->IsAnyKeyPressed(atn::Pad::PORT_0, 1) ||
            atn::Pad::instance_->IsAnyStickOn(atn::Pad::PORT_0)) {
            mIdleFrame = 0;
        }
        if (Config::instance_->mIsDemo && mIdleFrame > 3 * 60 * 30) {
            RequestRestart(0);
        }
    }
}

void ResetShutdown::RequestRestart(int isImmediate) {
    if (mIsSaving) {
        mRestartPending = 1;
        return;
    }
    mRestartRequest = 1;
    mIsImmediate = isImmediate;
    StopGame();
}

void ResetShutdown::RequestReturnToMenu(int isImmediate) {
    mMenuRequest = 1;
    mIsImmediate = isImmediate;
    StopGame();
}

void ResetShutdown::RequestReturnToDataManager(int isImmediate) {
    mDataManagerRequest = 1;
    mIsImmediate = isImmediate;
    StopGame();
}
