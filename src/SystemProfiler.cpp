// Measures the time of the parts of a frame and the used memory. The names of the file and of its class are
// descriptive.
#include "SystemProfiler.h"
#include "atn/MemoryManager.h"

SystemProfiler::SystemProfiler() {}

void SystemProfiler::fn_805A6BD8() {}

void SystemProfiler::CalcTimes() {
    mFrameTime = mFrame.GetMicroSeconds();
    mTaskTime = mTask.GetMicroSeconds();
    mDrawTime = mDraw.GetMicroSeconds();
    mSoundTime = mSound.GetMicroSeconds();
    mMem1Used = atn::MemoryManager::Instance()->mMem1.GetUsedSize();
    mMem2Used = atn::MemoryManager::Instance()->mMem2.GetUsedSize();
    mOverflowUsed = atn::MemoryManager::Instance()->mOverflow.GetUsedSize();
}

float SystemProfiler::GetFps() const {
    return 1000000.0f / mFrameTime;
}
