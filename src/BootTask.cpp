#include "BootTask.h"
#include "Config.h"
#include "GameSoundControl.h"
#include "MemoryTag.h"
#include "SetConfig.h"
#include "atn/AudioDevice.h"
#include "atn/Loader.h"
#include "atn/SequenceControl.h"
#include "atn/SoundManager.h"
#include "db/MapEnvSe.h"

atn::Task* BootTask::Create(atn::Task* const parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) BootTask(parent);
    }
    return 0;
}

bool BootTask::Query() {
    switch (mState) {
    case 0:
        if ((atn::Loader::sInstance->GetFlags() & TASK_FLAG_QUERIED) != TASK_FLAG_QUERIED) {
            break;
        }
        atn::Loader::sInstance->CreateLoadingTask();
        atn::AudioDevice::Order()->Open("/sound/LastWorld_xx.brsar");
        atn::SoundManager::instance_->mOutputMode = atn::AudioDevice::Order()->GetOutputMode();
        if (SetConfig::instance_ != 0) {
            SetConfig::instance_->LoadSoundMode();
        }
        LoadMapEnvSe();
        atn::AudioDevice::Order()->SetSoundHeap(GameSoundControl::GetSoundHeapSizeDungeon());
        mState = 1;
        /* fallthrough */
    case 1:
        if (!atn::Loader::sInstance->IsLoadingTaskNotReady()) {
            mState = 3;
        }
        break;
    }

    return mState == 3;
}

void BootTask::Execute() {
    DeleteTask();
    atn::SequenceControl::m_pSequenceControl->SetNextId(
        atn::SequenceControl::m_pSequenceControl->GetSequenceId(Config::instance_->mStartSequence.c_str()));
}
